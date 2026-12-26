package org.yars.communication;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.util.StringTokenizer;
import java.util.Vector;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class YarsClientCom
{
  private static final Pattern PORT          = Pattern.compile("--> port (\\d+) opened");
  private static final int     NO_PORT       = -1;
  // YARS says a moment before it listens that a port is open, if it is an older one
  private static final int     CONNECT_TRIES = 500;
  private static final int     CONNECT_PAUSE = 10; // milliseconds

  private LowLevelSocketCommunication _socket       = null;
  private Vector <Sensor>             _sensors      = null;
  private Vector <Motor>              _motors       = null;
  private String                      _name         = null;
  private int                         _sizeOfInt    = -1;
  private int                         _sizeOfDouble = -1;
  private boolean                     _ok           = true;
  private boolean                     _reset        = true;
  private boolean                     _end          = true;
  private boolean                     _resetSent    = false;
  private BlockingQueue <Integer>     _ports        = null; // null if only the caller knows them

  public YarsClientCom()
  { }

  public void connect() throws CommunicationException
  {
    connect("localhost", 4500);
  }

  public void connect(int port) throws CommunicationException
  {
    connect("localhost", port);
  }

  /** \brief Connects to a YARS that runs already.
   *
   * YARS opens a new port with each reset, and here only the caller can know
   * its number: the first update() after sendReset() closes the connection and
   * throws. Then call connect again with the port that YARS has printed.
   */
  public void connect(String hostname, int port) throws CommunicationException
  {
    _ports = null;
    __open(hostname, port, 1);
    __configuration();
    __printData();
  }

  /** \brief Connects to a YARS that this program has started, after a reset as well.
   *
   * Prints what YARS prints and looks for the ports in it.
   *
   * \param output what YARS prints, Process.getInputStream()
   */
  public void connect(InputStream output) throws CommunicationException
  {
    _ports = new LinkedBlockingQueue<Integer>();
    __readOutput(output, _ports);
    __openNextPort();
    __configuration();
    __printData();
  }

  public double getSensorValue(int sensorIndex, int valueIndex)
  {
    return _sensors.elementAt(sensorIndex).values.elementAt(valueIndex);
  }

  public void setMotorValue(int motorIndex, int valueIndex, double value)
  {
    _motors.elementAt(motorIndex).values.set(valueIndex, new Double(value));
  }

  public String getSensorName(int sensorIndex)
  {
    return _sensors.elementAt(sensorIndex).name;
  }

  public String getMotorName(int motorIndex)
  {
    return _motors.elementAt(motorIndex).name;
  }

  public Domain getSensorRawDomain(int sensorIndex, int valueIndex)
  {
    return _sensors.elementAt(sensorIndex).rawDomains.elementAt(valueIndex);
  }

  public Domain getSensorMappedDomain(int sensorIndex, int valueIndex)
  {
    return _sensors.elementAt(sensorIndex).mappedDomains.elementAt(valueIndex);
  }

  /** \brief Sends the values of the motors and receives those of the sensors.
   *
   * After sendReset() YARS starts the robots again in between.
   */
  public void update() throws CommunicationException
  {
    __sendMotorCommands();
    if(_resetSent)
    {
      __connectAgain();
    }
    // __checkStatus();
    __receiveSensorValues();
  }

  public boolean reset()
  {
    return _reset;
  }

  public boolean ok()
  {
    return _ok;
  }

  public boolean quit()
  {
    return _end;
  }

  public void sendReset()
  {
    _socket.sendString("RESET");
    _resetSent = true;
  }

  public void sendQuit()
  {
    _socket.sendString("QUIT");
    _socket.close();
  }

  /** \brief How often the solver goes over all joints and contacts within one
   * physics step, from the next physics step on. YARS ends with a message if
   * the number is not from 1 to 10000.
   */
  public void setSolverIterations(int solverIterations)
  {
    _socket.sendString("SET SOLVER ITERATIONS");
    _socket.sendInteger(solverIterations);
  }

  public int getSolverIterations() throws CommunicationException
  {
    _socket.sendString("GET SOLVER ITERATIONS");
    return _socket.receiveInteger();
  }

  /**
   * Where the robot shall go, drawn on the ground: the velocity along x and y in
   * m/s and where the front shall point, in degrees. An empty vector takes it away.
   */
  public void setTarget(Vector<Double> target)
  {
    _socket.sendString("SET TARGET");
    _socket.sendDoubleVector(target);
  }

  public Vector<Double> getTarget() throws CommunicationException
  {
    _socket.sendString("GET TARGET");
    return _socket.receiveDoubleVector();
  }

  /**
   * A line on the ground: x and y of each point in m. An empty vector takes it away.
   */
  public void setPath(Vector<Double> path)
  {
    _socket.sendString("SET PATH");
    _socket.sendDoubleVector(path);
  }

  public Vector<Double> getPath() throws CommunicationException
  {
    _socket.sendString("GET PATH");
    return _socket.receiveDoubleVector();
  }

  public int numberOfSensors()
  {
    return _sensors.size();
  }

  public int numberOfMotors()
  {
    return _motors.size();
  }

  public String robotName()
  {
    return _name;
  }

  public Sensor sensor(int index)
  {
    return _sensors.elementAt(index);
  }

  public Motor motor(int index)
  {
    return _motors.elementAt(index);
  }


  //**********************************************************************
  //**********************************************************************
  // PRIVATE FUNCTIONS
  //**********************************************************************
  //**********************************************************************

  //**********************************************************************
  // COMMUNICATION FUNCTIONS
  //**********************************************************************

  private void __open(String hostname, int port, int tries) throws CommunicationException
  {
    if(_socket != null)
    {
      _socket.close();
    }
    _socket    = new LowLevelSocketCommunication();
    _resetSent = false;
    _socket.connect(hostname, port);
    for(int i = 1; i < tries && !_socket.isConnected(); i++)
    {
      try
      {
        Thread.sleep(CONNECT_PAUSE);
      }
      catch(InterruptedException e)
      {
        Thread.currentThread().interrupt();
        break;
      }
      _socket.connect(hostname, port);
    }
    if(!_socket.isConnected())
    {
      throw new CommunicationException("Cannot connect to YARS at port " + port + " of " + hostname);
    }
  }

  private void __openNextPort() throws CommunicationException
  {
    int port = NO_PORT;
    try
    {
      port = _ports.take();
    }
    catch(InterruptedException e)
    {
      Thread.currentThread().interrupt();
    }
    if(port == NO_PORT)
    {
      _ports.add(NO_PORT); // it stays like this
      throw new CommunicationException("YARS ended before it opened a port");
    }
    __open("localhost", port, CONNECT_TRIES);
  }

  /** \brief After RESET and the values of the motors YARS closes the connection
   * and waits at a new port. The robot is the same, so its configuration as well.
   */
  private void __connectAgain() throws CommunicationException
  {
    _socket.close();
    if(_ports == null)
    {
      throw new CommunicationException("After a reset YARS waits at a new port and prints its number. Call connect with it.");
    }
    __openNextPort();
  }

  private static void __readOutput(final InputStream output, final BlockingQueue<Integer> ports)
  {
    Thread reader = new Thread()
    {
      public void run()
      {
        try
        {
          BufferedReader lines = new BufferedReader(new InputStreamReader(output));
          for(String line = lines.readLine(); line != null; line = lines.readLine())
          {
            System.out.println(line);
            Matcher m = PORT.matcher(line);
            if(m.find())
            {
              ports.add(Integer.parseInt(m.group(1)));
            }
          }
        }
        catch(IOException e)
        {
          // YARS has ended
        }
        ports.add(NO_PORT);
      }
    };
    reader.setDaemon(true);
    reader.start();
  }

  private void __sendMotorCommands() throws CommunicationException
  {
    _socket.sendString("ACTUATORS");
    Vector<Double> values = new Vector<Double>();
    for(int i = 0; i < _motors.size(); i++)
    {
      Motor motor = _motors.elementAt(i);
      for(int j = 0; j < motor.dimension; j++)
      {
        values.add(motor.values.elementAt(j));
      }
    }
    _socket.sendDoubleVector(values);
  }

  private void __checkStatus() throws CommunicationException
  {
    _ok    = false;
    _reset = false;
    _end   = false;
    _socket.sendString("STATUS");
    String status  = _socket.receiveString();
    if(status.equals("QUIT"))
    {
      _end = true;
    }
    if(status.equals("RESET"))
    {
      _reset = true;
    }
    if(status.equals("OK"))
    {
      _ok = true;
    }
  }

  /**
   * \todo throw exception
   */
  void __receiveSensorValues() throws CommunicationException
  {
    _socket.sendString("SENSORS");
    Vector<Double> values = _socket.receiveDoubleVector();
    int index = 0;
    for(int i = 0; i < _sensors.size(); i++)
    {
      Sensor s = _sensors.elementAt(i);
      for(int j = 0; j < s.values.size(); j++)
      {
        if(index < values.size())
        {
          s.values.set(j, values.elementAt(index));
          index++;
        }
      }
    }
  }

  //**********************************************************************
  // DEBUG FUNCTION
  //**********************************************************************

  private void __printData()
  {
    System.out.println("Data received form YARS:\n");
    System.out.println("  Robot name: " + _name);
    System.out.println("  Number of Sensors: " + _sensors.size());
    System.out.println("  Number of Motors: "  + _motors.size());
    for(int i = 0; i < _sensors.size(); i++)
    {
      Sensor s = _sensors.elementAt(i);
      System.out.println("    Sensor " + i);
      System.out.println("      Name " + s.name);
      System.out.println("      Dimension " + s.dimension);
      for(int j = 0; j < _sensors.elementAt(j).rawDomains.size(); j++)
      {
        System.out.println("        Raw Domain  ["
            + _sensors.elementAt(j).rawDomains.elementAt(j).min
            + ", "
            + _sensors.elementAt(j).rawDomains.elementAt(j).max
            + "]");
      }
      for(int j = 0; j < _sensors.elementAt(j).mappedDomains.size(); j++)
      {
        System.out.println("        Mapped Domain  ["
            + _sensors.elementAt(j).mappedDomains.elementAt(j).min
            + ", "
            + _sensors.elementAt(j).mappedDomains.elementAt(j).max
            + "]");
      }
    }
    for(int i = 0; i < _motors.size(); i++)
    {
      Motor motor = _motors.elementAt(i);
      System.out.println("    Motor " + i);
      System.out.println("      Name " + motor.name);
      System.out.println("      Dimension " + motor.dimension);
      for(int j = 0; j < _motors.elementAt(j).rawDomains.size(); j++)
      {
        System.out.println("        Raw Domain  ["
            + _motors.elementAt(j).rawDomains.elementAt(j).min
            + ", "
            + _motors.elementAt(j).rawDomains.elementAt(j).max
            + "]");
      }
      for(int j = 0; j < _motors.elementAt(j).mappedDomains.size(); j++)
      {
        System.out.println("        Mapped Domain  ["
            + _motors.elementAt(j).mappedDomains.elementAt(j).min
            + ", "
            + _motors.elementAt(j).mappedDomains.elementAt(j).max
            + "]");
      }
    }
  }

  //**********************************************************************
  // PARSE CONFIGURATION FUNCTIONS
  //**********************************************************************

  private void __configuration() throws CommunicationException
  {
    _sensors = new Vector<Sensor>();
    _motors  = new Vector<Motor>();
    String s;
    _socket.sendString("CONFIGURATION");
    s = _socket.receiveString();
    if(!s.equals("BEGIN CONFIGURATION"))
    {
      throw new CommunicationException("No configuration!");
    }
    while(!s.equals("END CONFIGURATION"))
    {
      s = _socket.receiveString();
      if(s.equals("BEGIN DATA TYPES"))
      {
        __readDataTypeSpecs();
      }
      if(s.equals("BEGIN ROBOT DATA"))
      {
        __readRobotInformation();
      }
    }
  }

  private void __readDataTypeSpecs() throws CommunicationException
  {
    String s = "";
    while(!s.equals("END DATA TYPES"))
    {
      s = _socket.receiveString();
      if(s.contains("INTEGER"))
      {
        StringTokenizer st = new StringTokenizer(s, " ");
        st.nextToken();
        _sizeOfInt = Integer.parseInt(st.nextToken());
      }
      if(s.contains("DOUBLE"))
      {
        StringTokenizer st = new StringTokenizer(s, " ");
        st.nextToken();
        _sizeOfDouble = Integer.parseInt(st.nextToken());
      }
    }
  }

  private void __readRobotInformation() throws CommunicationException
  {
    String s = "";
    while(!s.equals("END ROBOT DATA"))
    {
      s = _socket.receiveString();
      if(s.startsWith("NAME "))
      {
        StringTokenizer st = new StringTokenizer(s, " ");
        String t = st.nextToken();
        _name = s.substring(t.length(), s.length());
      }
      if(s.equals("BEGIN SENSOR"))
      {
        __readSensor();
      }
      if(s.equals("BEGIN ACTUATOR"))
      {
        __readMotor();
      }
    }
  }

  private void __readMotor() throws CommunicationException
  {
    String s = "";
    Motor motor = new Motor();
    while(!s.equals("END ACTUATOR"))
    {
      s = _socket.receiveString();
      if(s.startsWith("DIMENSION"))
      {
        __setDimension(s, motor);
      }
      if(s.startsWith("RAW DOMAIN"))
      {
        Domain d = new Domain();
        __addDomain(s, d);
        motor.rawDomains.add(d);
      }
      if(s.startsWith("MAPPED DOMAIN"))
      {
        Domain d = new Domain();
        __addDomain(s, d);
        motor.mappedDomains.add(d);
      }
      if(s.startsWith("NAME"))
      {
        __addEntityName(s, motor);
      }
    }
    _motors.add(motor);
  }

  private void __readSensor() throws CommunicationException
  {
    String s = "";
    Sensor sensor = new Sensor();
    while(!s.equals("END SENSOR"))
    {
      s = _socket.receiveString();
      if(s.startsWith("DIMENSION"))
      {
        __setDimension(s, sensor);
      }
      if(s.startsWith("RAW DOMAIN"))
      {
        Domain d = new Domain();
        __addDomain(s, d);
        sensor.rawDomains.add(d);
      }
      if(s.startsWith("MAPPED DOMAIN"))
      {
        Domain d = new Domain();
        __addDomain(s, d);
        sensor.mappedDomains.add(d);
      }
      if(s.startsWith("NAME"))
      {
        __addEntityName(s, sensor);
      }
    }
    _sensors.add(sensor);
  }

  private void __addEntityName(String s, Entity e)
  {
    StringTokenizer st = new StringTokenizer(s, " ");
    String prefix = st.nextToken();
    e.name = s.substring(prefix.length(), s.length());
  }

  private void __setDimension(String s, Entity e)
  {
    StringTokenizer st = new StringTokenizer(s, " ");
    st.nextToken();
    // YARS says the dimension of a sensor a second time, with the first domain
    // right behind the number: "DIMENSION 1INTERNAL DOMAIN 0 0.5"
    e.dimension = Integer.parseInt(st.nextToken().replaceFirst("[^0-9].*", ""));
    e.values.clear();
    for(int i = 0; i < e.dimension; i++)
    {
      e.values.add(new Double(0.0));
    }
  }

  private void __addDomain(String s, Domain d)
  {
    StringTokenizer st = new StringTokenizer(s, " ");
    st.nextToken();
    st.nextToken();
    d.min = Double.parseDouble(st.nextToken().trim());
    d.max = Double.parseDouble(st.nextToken().trim());
  }
}
