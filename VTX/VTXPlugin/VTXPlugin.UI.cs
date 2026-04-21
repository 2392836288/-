using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Media;
using System.Windows.Shapes;

namespace VTXPlugin;

/// <summary>
/// 侧栏面板：状态 + 打开 WhizKid 控制台
/// </summary>
public partial class VTXPlugin
{
    private static readonly Color AccentColor = Color.FromRgb(0x00, 0xD4, 0xAA);
    private static readonly Color BgCard = Color.FromRgb(0x26, 0x26, 0x26);
    private static readonly Color BgLight = Color.FromRgb(0x1A, 0x1A, 0x1A);
    private static readonly Color BorderCol = Color.FromRgb(0x3D, 0x3D, 0x3D);
    private static readonly Color TextPrimary = Color.FromRgb(0xFF, 0xFF, 0xFF);
    private static readonly Color TextSecondary = Color.FromRgb(0x9C, 0xA3, 0xAF);

    public FrameworkElement? GetSettingsView()
    {
        if (_settingsView != null) return _settingsView;

        var panel = new StackPanel { Background = Brushes.Transparent, Margin = new Thickness(8) };

        // 状态卡片
        var card = new Border
        {
            Background = new SolidColorBrush(BgCard),
            BorderBrush = new SolidColorBrush(BorderCol),
            BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(6),
            Padding = new Thickness(12),
            Margin = new Thickness(0, 0, 0, 12)
        };
        var cardStack = new StackPanel();

        // 连接状态行
        cardStack.Children.Add(MakeStatusRow(nameof(ConnectionStatus), nameof(IsConnected)));
        // 自瞄状态行
        cardStack.Children.Add(MakeAimStatusRow());

        card.Child = cardStack;
        panel.Children.Add(card);

        // 自瞄开关按钮
        var aimBtn = new Button
        {
            Background = new SolidColorBrush(AccentColor),
            Foreground = new SolidColorBrush(Colors.Black),
            BorderThickness = new Thickness(0),
            Padding = new Thickness(12, 8, 12, 8),
            FontSize = 12,
            FontWeight = FontWeights.SemiBold,
            Cursor = System.Windows.Input.Cursors.Hand,
            Margin = new Thickness(0, 0, 0, 8)
        };
        aimBtn.SetBinding(Button.ContentProperty, new Binding(nameof(AimButtonText)) { Source = this });
        aimBtn.Click += (_, _) => ToggleAim();
        panel.Children.Add(aimBtn);

        // 打开设置窗口按钮
        var settingsBtn = new Button
        {
            Content = "打开设置窗口",
            Background = new SolidColorBrush(BgLight),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderCol),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(12, 8, 12, 8),
            FontSize = 12,
            Cursor = System.Windows.Input.Cursors.Hand,
            Margin = new Thickness(0, 0, 0, 8)
        };
        settingsBtn.Click += (_, _) => ShowSettingsWindow();
        panel.Children.Add(settingsBtn);

        // 提示
        panel.Children.Add(new TextBlock
        {
            Text = "按 DEL 键切换自瞄",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            HorizontalAlignment = HorizontalAlignment.Center
        });

        _settingsView = panel;
        return _settingsView;
    }

    public void ShowSettingsWindow()
    {
        if (_settingsWindow == null || !_settingsWindow.IsLoaded)
        {
            _settingsWindow = new SettingsWindow(this);
            _settingsWindow.Closed += (_, _) => _settingsWindow = null;
        }
        if (_settingsWindow.WindowState == WindowState.Minimized)
            _settingsWindow.WindowState = WindowState.Normal;
        _settingsWindow.Show();
        _settingsWindow.Activate();
    }

    public void CloseSettingsWindow()
    {
        _settingsWindow?.Close();
        _settingsWindow = null;
    }

    private StackPanel MakeStatusRow(string textBinding, string indicatorBinding)
    {
        var row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 8) };
        var dot = new Ellipse { Width = 8, Height = 8, Margin = new Thickness(0, 0, 6, 0) };
        dot.SetBinding(Ellipse.FillProperty, new Binding(indicatorBinding) { Source = this, Converter = new BoolToColorConverter() });
        row.Children.Add(dot);
        var txt = new TextBlock { Foreground = new SolidColorBrush(TextSecondary), FontSize = 11 };
        txt.SetBinding(TextBlock.TextProperty, new Binding(textBinding) { Source = this });
        row.Children.Add(txt);
        return row;
    }

    private StackPanel MakeAimStatusRow()
    {
        var row = new StackPanel { Orientation = Orientation.Horizontal };
        var dot = new Ellipse { Width = 8, Height = 8, Margin = new Thickness(0, 0, 6, 0) };
        dot.SetBinding(Ellipse.FillProperty, new Binding(nameof(AimEnabled)) { Source = this, Converter = new BoolToColorConverter() });
        row.Children.Add(dot);
        var txt = new TextBlock { Foreground = new SolidColorBrush(TextSecondary), FontSize = 11 };
        txt.SetBinding(TextBlock.TextProperty, new Binding(nameof(AimEnabled))
        {
            Source = this,
            Converter = new BoolToTextConverter("自瞄已开启", "自瞄已关闭")
        });
        row.Children.Add(txt);
        return row;
    }
}
