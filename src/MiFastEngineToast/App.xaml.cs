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
        private void Application_Startup(object sender, StartupEventArgs e)
        {
            //base.OnStartup(e);

            // Process command line arguments
            if (e.Args != null && e.Args.Length > 1)
            {
                int eventID = 0;
                string message = string.Empty;

                if (int.TryParse(e.Args[0], out eventID))
                {
                    message = e.Args[1];

                    var mainWindow = new MainWindow();
                    mainWindow.Show();
                    if (eventID == 0)
                    {
                        mainWindow.ShowToast(message, 4);
                    }
                    else
                    {
                        mainWindow.ShowToast2(message, 4);
                    }
                }
            }
            else
            {
                Environment.Exit(0);
            }
        }

    }

}
