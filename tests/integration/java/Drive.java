import org.yars.communication.YarsClientCom;

/** The same as cpp_client.cpp for the Java client. The arguments are the command that starts YARS. */
public class Drive
{
  public static void main(String argv[]) throws Exception
  {
    YarsClientCom com = new YarsClientCom();
    com.connect(new ProcessBuilder(argv).redirectErrorStream(true).start().getInputStream());
    for(int run = 0; run < 3; run++)
    {
      com.setMotorValue(0, 0, 0);
      com.setMotorValue(1, 0, 0);
      com.sendReset();
      com.update();
      com.setMotorValue(0, 0, 0.6);
      com.setMotorValue(1, 0, 0.2);
      for(int step = 0; step < 10; step++)
      {
        com.update();
        String line = "client " + run + ":";
        for(int i = 0; i < com.numberOfSensors(); i++)
        {
          for(int j = 0; j < com.sensor(i).dimension; j++)
          {
            line += " " + Double.toHexString(com.getSensorValue(i, j));
          }
        }
        System.out.println(line);
      }
    }
    com.sendQuit();
    System.out.println("client end");
  }
}
