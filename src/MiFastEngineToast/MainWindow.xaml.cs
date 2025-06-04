using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Navigation;
using System.Windows.Shapes;
using System.Windows.Threading;

namespace MiFastEngineToast
{
    /// <summary>
    /// MainWindow.xaml 的交互逻辑
    /// </summary>
    public partial class MainWindow : Window
    {
        DispatcherTimer checkTimer = new DispatcherTimer();
        public MainWindow(string titleWnd)
        {
            InitializeComponent();
            this.Title = titleWnd;

            checkTimer.Interval = TimeSpan.FromSeconds(1);
            checkTimer.Tick += (s, e) =>
            {
                if (ToastStackPanel.Children.Count == 0)
                {
                    checkTimer.Stop();
                    Application.Current.Shutdown();
                }
            };
        }

        private void Window_Loaded(object sender, RoutedEventArgs e)
        {
            // 获取屏幕尺寸
            var WorkAreaWidth = SystemParameters.WorkArea.Width;
            var WorkAreaHeight = SystemParameters.WorkArea.Height;

            // 设置窗口大小和位置
            this.Height = SystemParameters.WorkArea.Height;
            this.Left = WorkAreaWidth - this.Width;
            this.Top = WorkAreaHeight - this.Height;
        }

        public void ShowToast(string message, int durationInSeconds)
        {
            ToastControl toastNotification = new ToastControl(durationInSeconds, message);
            ToastStackPanel.Children.Insert(0, toastNotification);
            toastNotification.ShowToast();

            if(!checkTimer.IsEnabled)
            {
                checkTimer.Start();
            }
        }
        public void ShowToast2(string message, int durationInSeconds)
        {
            ToastControl2 toastNotification = new ToastControl2(durationInSeconds, message);
            ToastStackPanel.Children.Insert(0, toastNotification);
            toastNotification.ShowToast();

            if(!checkTimer.IsEnabled)
            {
                checkTimer.Start();
            }
        }
    }
}
