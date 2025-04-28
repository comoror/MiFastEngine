using Microsoft.Win32;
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
            string registryPath = @"Software\MI\MiFastEngine\Toast";
            using (RegistryKey key = Registry.CurrentUser.OpenSubKey(registryPath))
            {
                if (key != null)
                {
                    var disabledUntilValue = key.GetValue("DisabledUntil") as string;
                    if (disabledUntilValue != null)
                    {
                        DateTime disabledUntil;
                        if (DateTime.TryParseExact(disabledUntilValue, "yyyy-MM-dd HH:mm:ss", 
                            System.Globalization.CultureInfo.InvariantCulture, 
                            System.Globalization.DateTimeStyles.None, out disabledUntil))
                        {
                            if (DateTime.Now < disabledUntil)
                            {
                                Environment.Exit(-1);
                            }
                        }
                    }
                }
            }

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
                        mainWindow.ShowToast(message, 5);
                    }
                    else
                    {
                        if (eventID == 6)  //explorer_hang
                        {
                            mainWindow.ShowToast2(message, 100);
                        }
                        else
                        {
                            mainWindow.ShowToast2(message, 5);
                        }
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
