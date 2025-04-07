using System;
using System.Collections.Generic;
using System.Configuration;
using System.Data;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Xml.Linq;

namespace MiFastEngineToast
{
    /// <summary>
    /// App.xaml 的交互逻辑
    /// </summary>
    public partial class App : Application
    {
        Dictionary<int, EventMessage> messages;
        private void Application_Startup(object sender, StartupEventArgs e)
        {
            //base.OnStartup(e);

            // Process command line arguments
            if (e.Args != null && e.Args.Length > 0)
            {
                int eventID = 0;
                string title = string.Empty;
                string message = string.Empty;

                if (int.TryParse(e.Args[0], out eventID))
                {
                    string exePath = System.Reflection.Assembly.GetExecutingAssembly().Location;
                    string exeDir = System.IO.Path.GetDirectoryName(exePath);
                    string xmlPath = System.IO.Path.Combine(exeDir, "Message.XML");
                    int count = LoadXml(xmlPath);

                    if (messages.TryGetValue(eventID, out EventMessage msg))
                    {
                        title = msg.Title;
                        message = msg.Content;
                    }
                    else
                    {
                        if(e.Args.Length > 2)
                        {
                            title = e.Args[1];
                            message = e.Args[2];
                        }
                        else
                        {
                            //MessageBox.Show("未找到对应的事件ID，请检查Message.XML文件", "错误", MessageBoxButton.OK, MessageBoxImage.Error);
                            Environment.Exit(0);
                        }
                    }

                    var mainWindow = new MainWindow();
                    mainWindow.Show();
                    mainWindow.ShowToast(title, message, 4);
                }
            }
            else
            {
                Environment.Exit(0);
            }
        }

        private int LoadXml(string xml)
        {
            try
            {
                messages = new Dictionary<int, EventMessage>();
                XDocument doc = XDocument.Load(xml);
                /*
                 <?xml version="1.0" encoding="utf-8" ?>
<Warning>
  <Message ID="0">
    <Title>警告：CPU温度过高</Title>
    <Content>
      CPU温度过高(大于100℃)，请检查散热
    </Content>
  </Message>
  <Message ID="1">
    <Title>警告：CPU PL1值过低</Title>
    <Content>
      CPU PL1设置过低（小于12W），将影响系统正常工作
    </Content>
  </Message>
</Warning>*/
                foreach (XElement messageElement in doc.Descendants("Message"))
                {
                    var message = new EventMessage
                    {
                        ID = int.Parse(messageElement.Attribute("ID").Value),
                        Title = messageElement.Element("Title").Value.Trim(),
                        Content = messageElement.Element("Content").Value.Trim()
                    };
                    messages[message.ID] = message;
                }
            }
            catch (Exception ex)
            {
                // Handle XML parsing errors
                return -1;
            }
            return messages.Count;
        }
    }

    public class EventMessage
    {
        public int ID { get; set; }
        public string Title { get; set; }
        public string Content { get; set; }
    }
}
