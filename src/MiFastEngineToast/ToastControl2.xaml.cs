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
    /// ToastControl2.xaml 的交互逻辑
    /// </summary>
    public partial class ToastControl2 : UserControl
    {
        DispatcherTimer timer = null;
        int m_totalSeconds = 0;
        //string m_toastTitle = "";
        //string m_toastContent = "";

        public ToastControl2(int durationInSeconds, string toastBody)
        {
            InitializeComponent();
            m_totalSeconds = durationInSeconds;
            //m_toastTitle = toastTitle;
            //m_toastContent = toastBody;

            //txtToastTitle.Text = toastTitle;
            txtToastBody.Text = toastBody;// + ": " + m_totalSeconds.ToString();

            timer = new DispatcherTimer();
            timer.Interval = TimeSpan.FromSeconds(1);
            timer.Tick += (s, e) =>
            {
                m_totalSeconds--;

                if (m_totalSeconds == 0)
                {
                    var parent = this.Parent as Panel;
                    if (parent != null)
                    {
                        parent.Children.Remove(this);
                    }
                    timer.Stop();
                }
                //else
                //{
                //    txtToastBody.Text = m_toastContent + ": " + m_totalSeconds.ToString();
                //}
            };

            this.MouseEnter += (s, e) => { timer?.Stop(); };
            this.MouseLeave += (s, e) => { timer?.Start(); };
        }

        private void CloseButton_Click(object sender, RoutedEventArgs e)
        {
            var parent = this.Parent as Panel;
            if (parent != null)
            {
                parent.Children.Remove(this);
            }
        }

        public void ShowToast()
        {
            timer.Start();
        }

        private void ConfirmButton_Click(object sender, RoutedEventArgs e)
        {
            var parent = this.Parent as Panel;
            if (parent != null)
            {
                parent.Children.Remove(this);
            }

            //return code change to 1
            Environment.Exit(1);
        }
    }
}
