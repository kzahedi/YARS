package org.yars.communication;

import java.io.DataInputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.net.Socket;
import java.util.Vector;


/** \brief Implements the YARS socket communication for Java.
 * \todo Unit test
 */
public class LowLevelSocketCommunication
{

  private DataInputStream _in           = null;
  private OutputStream    _out          = null;
  private Socket          _clientSocket = null;

  /** \brief The function to open a port to YARS. See isConnected() whether it worked.
   */
  public void connect(String host, int port)
  {
    close();
    try
    {
      _clientSocket = new Socket(host, port);
      _clientSocket.setTcpNoDelay(true);
      _in  = new DataInputStream(_clientSocket.getInputStream());
      _out = _clientSocket.getOutputStream();
    }
    catch (IOException e)
    {
      close();
    }
  }

  public boolean isConnected()
  {
    return _clientSocket != null;
  }

  public void close()
  {
    if(_clientSocket != null)
    {
      try
      {
        _clientSocket.close();
      }
      catch (IOException e)
      {
        // Nothing is lost: everything has been sent.
      }
    }
    _clientSocket = null;
    _in  = null;
    _out = null;
  }

  public void sendString(String s)
  {
    Buffer b = new Buffer(s);
    __send(b);
  }

  public String receiveString() throws CommunicationException
  {
    Buffer b = __receive();
    return b.stringValue();
  }

  public void sendInteger(Integer i)
  {
    Buffer b = new Buffer(i);
    __send(b);
  }

  /**
   * \todo throw exception
   */
  public int receiveInteger() throws CommunicationException
  {
    Buffer b = __receive();
    return b.intValue();
  }

  public void sendDouble(Double d)
  {
    Buffer b = new Buffer(d);
    __send(b);
  }

  public double receiveDouble() throws CommunicationException
  {
    Buffer b = __receive();
    return b.doubleValue();
  }

  public void sendIntVector(Vector<Integer> vi)
  {
    Buffer b = new Buffer(vi, (int)0);
    __send(b);
  }

  public Vector<Integer> receiveIntVector() throws CommunicationException
  {
    Buffer b = __receive();
    return b.intVector();
  }

  public void sendDoubleVector(Vector<Double> vd)
  {
    Buffer b = new Buffer(vd, (double)0.0);
    __send(b);
  }

  public Vector<Double> receiveDoubleVector() throws CommunicationException
  {
    Buffer b = __receive();
    return b.doubleVector();
  }
  
  /** \brief If YARS is gone this does nothing, the next receive says it. */
  private void __send(Buffer b)
  {
    if(_out == null)
    {
      return;
    }
    try
    {
      _out.write(b.bytes(), 0, b.size() + 1);
    }
    catch(IOException e)
    {
      close();
    }
  }

  private Buffer __receive() throws CommunicationException
  {
    if(_in == null)
    {
      throw new CommunicationException("There is no connection to YARS");
    }
    try
    {
      Buffer b = new Buffer((char)_in.readByte());
      switch(b.label())
      {
        case Buffer.INTEGER:
          __read(b, 1, 4);
          break;
        case Buffer.DOUBLE:
          __read(b, 1, 8);
          break;
        case Buffer.STRING:
          __read(b, __readInt(), 1);
          break;
        case Buffer.INTEGER_VECTOR:
          __read(b, __readInt(), 4); /** \todo get 4 from handshake? */
          break;
        case Buffer.DOUBLE_VECTOR:
          __read(b, __readInt(), 8); /** \todo get 8 from handshake? */
          break;
        default:
          throw new CommunicationException("YARS sent the unknown type " + (int)b.label());
      }
      return b;
    }
    catch(IOException e)
    {
      close();
      throw new CommunicationException("YARS closed the connection");
    }
  }

  private void __read(Buffer b, int numberOfValues, int size) throws IOException
  {
    byte[] bytes = new byte[numberOfValues * size];
    _in.readFully(bytes);
    b.add(bytes);
  }

  private int __readInt() throws IOException
  {
    return Integer.reverseBytes(_in.readInt()); // the lowest byte comes first
  }
}
