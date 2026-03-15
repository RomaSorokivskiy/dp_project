using Avalonia.Controls;
using ObjectTracker.UI.ViewModels;

namespace ObjectTracker.UI;

public partial class MainWindow : Window
{
    public MainWindow()
    {
        InitializeComponent();
        DataContext = new MainWindowViewModel();
    }
}
