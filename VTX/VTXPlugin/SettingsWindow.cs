using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Data;
using System.Windows.Media;
using System.Windows.Shapes;

namespace VTXPlugin;

/// <summary>
/// 全屏设置：WhizKid 式 Tab 与深紫卡片布局（VortexVisual 宿主）
/// </summary>
public class SettingsWindow : Window
{
    private readonly VTXPlugin _plugin;

    // 颜色常量（设备页偏 WhizKid 深紫风格）
    private static readonly Color BackgroundMain  = Color.FromRgb(0x08, 0x09, 0x12);
    private static readonly Color BackgroundCard  = Color.FromRgb(0x11, 0x12, 0x1D);
    private static readonly Color ControlBg       = Color.FromRgb(0x1B, 0x1A, 0x2A);
    private static readonly Color AccentColor     = Color.FromRgb(0x8B, 0x5C, 0xFF);
    private static readonly Color BorderColorVal  = Color.FromRgb(0x3A, 0x2F, 0x5C);
    private static readonly Color TextPrimary     = Color.FromRgb(0xFF, 0xFF, 0xFF);
    private static readonly Color TextSecondary   = Color.FromRgb(0x9C, 0xA3, 0xAF);
    private static readonly Color ColorRed        = Color.FromRgb(0xFF, 0x4D, 0x4D);
    private static readonly Color ColorGreen      = Color.FromRgb(0x32, 0xD7, 0x8F);

    public SettingsWindow(VTXPlugin plugin)
    {
        _plugin = plugin;
        Title = "WhizKid 控制台";
        Width = 980; Height = 700;
        MinWidth = 860; MinHeight = 560;
        Background = new SolidColorBrush(BackgroundMain);
        Foreground = new SolidColorBrush(TextPrimary);
        WindowStartupLocation = WindowStartupLocation.CenterScreen;
        ResizeMode = ResizeMode.CanResize;

        var root = new DockPanel();

        // 顶部状态栏
        root.Children.Add(BuildTopBar());

        // 标签页主体
        var tabCtrl = BuildTabControl();
        DockPanel.SetDock(tabCtrl, Dock.Top);
        root.Children.Add(tabCtrl);

        Content = root;
    }

    // ===================== 顶部状态栏 =====================
    private UIElement BuildTopBar()
    {
        var bar = new Border
        {
            Background = new SolidColorBrush(BackgroundCard),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(0, 0, 0, 1),
            Padding = new Thickness(14, 8, 14, 8)
        };
        DockPanel.SetDock(bar, Dock.Top);

        var panel = new StackPanel { Orientation = Orientation.Horizontal };

        // 连接状态指示灯
        var connDot = new Ellipse { Width = 10, Height = 10, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 6, 0) };
        connDot.SetBinding(Ellipse.FillProperty, new Binding(nameof(_plugin.IsConnected))
        {
            Source = _plugin, Mode = BindingMode.OneWay,
            Converter = new BoolToColorBrushConverter(ColorGreen, ColorRed)
        });
        panel.Children.Add(connDot);

        var connLabel = new TextBlock { Foreground = new SolidColorBrush(TextSecondary), FontSize = 11, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 20, 0) };
        connLabel.SetBinding(TextBlock.TextProperty, new Binding(nameof(_plugin.ConnectionStatus)) { Source = _plugin, Mode = BindingMode.OneWay });
        panel.Children.Add(connLabel);

        // 自瞄开关
        var aimCheck = new CheckBox
        {
            Content = "自瞄",
            Foreground = new SolidColorBrush(TextPrimary),
            VerticalContentAlignment = VerticalAlignment.Center,
            FontSize = 12,
            Margin = new Thickness(0, 0, 8, 0)
        };
        aimCheck.SetBinding(CheckBox.IsCheckedProperty, new Binding(nameof(_plugin.AimEnabled)) { Source = _plugin, Mode = BindingMode.TwoWay });
        panel.Children.Add(aimCheck);

        panel.Children.Add(new TextBlock
        {
            Text = "DEL 切换",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            VerticalAlignment = VerticalAlignment.Center
        });

        bar.Child = panel;
        return bar;
    }

    // ===================== 标签页 =====================
    private TabControl BuildTabControl()
    {
        var tab = new TabControl
        {
            Background = new SolidColorBrush(BackgroundMain),
            BorderThickness = new Thickness(0),
            Padding = new Thickness(0)
        };

        // 自定义 TabItem 样式
        var tabStyle = BuildTabItemStyle();

        TabItem Make(string header, UIElement content)
        {
            var item = new TabItem { Header = header, Style = tabStyle };
            var scroll = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled,
                Background = new SolidColorBrush(BackgroundMain),
                Content = content
            };
            item.Content = scroll;
            return item;
        }

        tab.Items.Add(Make("设备", BuildDevicePanel()));
        tab.Items.Add(Make("自瞄", BuildAimbotPanel()));
        tab.Items.Add(Make("鼠标死区", BuildMouseDeadzonePanel()));
        tab.Items.Add(Make("压枪", BuildRecoilPanel()));
        tab.Items.Add(Make("扳机", BuildTriggerPanel()));
        tab.Items.Add(Make("多功能", BuildMultiFunctionPanel()));
        tab.Items.Add(Make("自动闪避", BuildDodgePanel()));
        tab.Items.Add(Make("透视", BuildEspPanel()));
        tab.Items.Add(Make("准心找色", BuildCrosshairPanel()));
        tab.Items.Add(Make("配置", BuildConfigPanel()));

        return tab;
    }

    private Style BuildTabItemStyle()
    {
        var style = new Style(typeof(TabItem));
        style.Setters.Add(new Setter(TabItem.BackgroundProperty, new SolidColorBrush(Colors.Transparent)));
        style.Setters.Add(new Setter(TabItem.ForegroundProperty, new SolidColorBrush(TextSecondary)));
        style.Setters.Add(new Setter(TabItem.BorderThicknessProperty, new Thickness(0)));
        style.Setters.Add(new Setter(TabItem.PaddingProperty, new Thickness(14, 8, 14, 8)));
        style.Setters.Add(new Setter(TabItem.FontSizeProperty, 12.0));
        style.Setters.Add(new Setter(TabItem.CursorProperty, System.Windows.Input.Cursors.Hand));

        var template = new ControlTemplate(typeof(TabItem));
        var borderFactory = new FrameworkElementFactory(typeof(Border));
        borderFactory.SetValue(Border.BackgroundProperty, new SolidColorBrush(Colors.Transparent));
        borderFactory.SetValue(Border.BorderThicknessProperty, new Thickness(0, 0, 0, 2));
        borderFactory.SetValue(Border.PaddingProperty, new Thickness(14, 8, 14, 8));

        var contentFactory = new FrameworkElementFactory(typeof(ContentPresenter));
        contentFactory.SetValue(ContentPresenter.ContentSourceProperty, "Header");
        contentFactory.SetValue(ContentPresenter.HorizontalAlignmentProperty, HorizontalAlignment.Center);
        borderFactory.AppendChild(contentFactory);
        template.VisualTree = borderFactory;

        // 选中触发器
        var selectedTrigger = new Trigger { Property = TabItem.IsSelectedProperty, Value = true };
        selectedTrigger.Setters.Add(new Setter(TabItem.ForegroundProperty, new SolidColorBrush(AccentColor)));
        selectedTrigger.Setters.Add(new Setter(Border.BorderBrushProperty, new SolidColorBrush(AccentColor)));
        template.Triggers.Add(selectedTrigger);

        style.Setters.Add(new Setter(TabItem.TemplateProperty, template));
        return style;
    }


    // ===================== 设备页（WhizKid 风格：左参数 + 右状态/提示/按键；手搓子项仅启用后显示）====================
    private StackPanel BuildDevicePanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };
        var grid = new Grid();
        grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.6, GridUnitType.Star) });
        grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.0, GridUnitType.Star) });

        var leftCol = new StackPanel { Margin = new Thickness(0, 0, 10, 0) };
        var rightCol = new StackPanel();

        var devCard = CreateCard("设备与连接");
        var devContent = GetCardContent(devCard);
        devContent.Children.Add(CreateLabel("设备类型"));
        var deviceCombo = CreateComboBox(_plugin.DeviceTypes);
        deviceCombo.SetBinding(ComboBox.SelectedItemProperty, CreateBinding(nameof(_plugin.SelectedDeviceType)));
        devContent.Children.Add(deviceCombo);

        var comRow = new StackPanel { Margin = new Thickness(0, 4, 0, 0) };
        comRow.SetBinding(StackPanel.VisibilityProperty, new Binding(nameof(_plugin.IsSerialDevice)) { Source = _plugin, Converter = new BoolToVisConverter() });
        comRow.Children.Add(CreateLabel("COM端口"));
        var comCombo = CreateComboBox(_plugin.AvailableComPorts);
        comCombo.IsEditable = true;
        comCombo.SetBinding(ComboBox.SelectedItemProperty, CreateBinding(nameof(_plugin.SelectedComPort)));
        comRow.Children.Add(comCombo);
        comRow.Children.Add(CreateLabel("波特率"));
        comRow.Children.Add(CreateTextBox(nameof(_plugin.BaudRate)));
        comRow.Children.Add(CreateToggleRow("开启 4M 切速", nameof(_plugin.MakcuUpgrade4MBaud)));
        devContent.Children.Add(comRow);

        var netRow = new StackPanel { Margin = new Thickness(0, 4, 0, 0) };
        netRow.SetBinding(StackPanel.VisibilityProperty, new Binding(nameof(_plugin.IsNetDevice)) { Source = _plugin, Converter = new BoolToVisConverter() });
        netRow.Children.Add(CreateLabel("IP"));
        netRow.Children.Add(CreateTextBox(nameof(_plugin.NetIP)));
        netRow.Children.Add(CreateLabel("端口"));
        netRow.Children.Add(CreateTextBox(nameof(_plugin.NetPort)));
        netRow.Children.Add(CreateLabel("UUID"));
        netRow.Children.Add(CreateTextBox(nameof(_plugin.NetUUID)));
        devContent.Children.Add(netRow);

        var dhzRow = new StackPanel { Margin = new Thickness(0, 4, 0, 0) };
        dhzRow.SetBinding(StackPanel.VisibilityProperty, new Binding(nameof(_plugin.IsDhzDevice)) { Source = _plugin, Converter = new BoolToVisConverter() });
        dhzRow.Children.Add(CreateLabel("DhzBox IP"));
        dhzRow.Children.Add(CreateTextBox(nameof(_plugin.DhzIP)));
        dhzRow.Children.Add(CreateLabel("DhzBox 端口"));
        dhzRow.Children.Add(CreateTextBox(nameof(_plugin.DhzPort)));
        dhzRow.Children.Add(CreateLabel("DhzBox RANDOM"));
        dhzRow.Children.Add(CreateTextBox(nameof(_plugin.DhzRandom)));
        devContent.Children.Add(dhzRow);

        var btnRow = new WrapPanel { Margin = new Thickness(0, 10, 0, 0) };
        var connBtn = CreatePrimaryButton("连接设备", () => _plugin.ToggleConnection());
        connBtn.SetBinding(Button.ContentProperty, new Binding(nameof(_plugin.ConnectButtonText)) { Source = _plugin });
        btnRow.Children.Add(connBtn);
        var reconnectBtn = CreateSmallButton("重连设备", () => _plugin.Reconnect());
        reconnectBtn.Margin = new Thickness(8, 0, 0, 0);
        reconnectBtn.SetBinding(Button.VisibilityProperty, new Binding(nameof(_plugin.IsConnected)) { Source = _plugin, Converter = new BoolToVisConverter() });
        btnRow.Children.Add(reconnectBtn);
        var testBtn = CreateSmallButton("测试移动", () => _plugin.TestMove());
        testBtn.Margin = new Thickness(8, 0, 0, 0);
        testBtn.SetBinding(Button.VisibilityProperty, new Binding(nameof(_plugin.IsConnected)) { Source = _plugin, Converter = new BoolToVisConverter() });
        btnRow.Children.Add(testBtn);
        devContent.Children.Add(btnRow);
        leftCol.Children.Add(devCard);

        var stateCard = CreateCard("连接状态");
        var stateContent = GetCardContent(stateCard);
        var badge = new Border { CornerRadius = new CornerRadius(10), Padding = new Thickness(10, 3, 10, 3), Margin = new Thickness(0, 0, 0, 8) };
        badge.SetBinding(Border.BackgroundProperty, new Binding(nameof(_plugin.IsConnected))
        {
            Source = _plugin,
            Converter = new BoolToColorBrushConverter(Color.FromArgb(0xF2, 0x1F, 0x5A, 0x3E), Color.FromArgb(0xF2, 0x62, 0x28, 0x3A))
        });
        var badgeTxt = new TextBlock { Foreground = new SolidColorBrush(TextPrimary), FontSize = 11, FontWeight = FontWeights.SemiBold };
        badgeTxt.SetBinding(TextBlock.TextProperty, new Binding(nameof(_plugin.IsConnected)) { Source = _plugin, Converter = new BoolToTextConverter("已连接", "未连接") });
        badge.Child = badgeTxt;
        stateContent.Children.Add(badge);
        var statusTxt = new TextBlock { Foreground = new SolidColorBrush(TextSecondary), FontSize = 11, TextWrapping = TextWrapping.Wrap };
        statusTxt.SetBinding(TextBlock.TextProperty, new Binding(nameof(_plugin.ConnectionStatus)) { Source = _plugin, StringFormat = "连接状态: {0}" });
        stateContent.Children.Add(statusTxt);
        rightCol.Children.Add(stateCard);

        var noteCard = CreateCard("设备提示");
        var noteContent = GetCardContent(noteCard);
        noteContent.Children.Add(new TextBlock
        {
            Text = "说明：波特率须与设备当前串口线速率一致。\n若已连接但按键/移动无反应，多数是速率不一致：可改为 4000000，或保持 115200 并勾选 4M 切速后重连。\n若 4M 异常可恢复 115200 并关闭 4M 切速。",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            TextWrapping = TextWrapping.Wrap,
            LineHeight = 16
        });
        rightCol.Children.Add(noteCard);

        var btnStateCard = CreateCard("按键状态");
        var btnStateContent = GetCardContent(btnStateCard);
        var btnWrap = new WrapPanel();
        btnWrap.Children.Add(CreateButtonIndicator("左键", nameof(_plugin.LeftButtonDown)));
        btnWrap.Children.Add(CreateButtonIndicator("右键", nameof(_plugin.RightButtonDown)));
        btnWrap.Children.Add(CreateButtonIndicator("中键", nameof(_plugin.MiddleButtonDown)));
        btnWrap.Children.Add(CreateButtonIndicator("侧键1", nameof(_plugin.Side1ButtonDown)));
        btnWrap.Children.Add(CreateButtonIndicator("侧键2", nameof(_plugin.Side2ButtonDown)));
        btnStateContent.Children.Add(btnWrap);
        rightCol.Children.Add(btnStateCard);

        var manualCard = CreateCard("手搓模式");
        var manualContent = GetCardContent(manualCard);
        manualContent.Children.Add(CreateToggleRow("手搓模式(去热键)", nameof(_plugin.ManualModeEnabled)));
        var manualOptions = new StackPanel { Margin = new Thickness(0, 2, 0, 0) };
        manualOptions.SetBinding(StackPanel.VisibilityProperty, new Binding(nameof(_plugin.ManualModeEnabled))
        {
            Source = _plugin,
            Mode = BindingMode.OneWay,
            Converter = new BoolToVisConverter()
        });
        manualOptions.Children.Add(CreateToggleRow("持续自瞄", nameof(_plugin.ManualContinuousAim)));
        manualOptions.Children.Add(CreateToggleRow("持续扳机", nameof(_plugin.ManualContinuousTrigger)));
        manualOptions.Children.Add(CreateToggleRow("手搓动作需找色命中", nameof(_plugin.ManualRequireCrosshairHit)));
        manualOptions.Children.Add(CreateToggleRow("手搓压枪", nameof(_plugin.ManualRecoil)));
        manualOptions.Children.Add(new TextBlock
        {
            Text = "手搓模式下：业务功能不再依赖热键，按勾选持续运行（仅保留紧急停机/总开关热键）。",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 6, 0, 0),
            LineHeight = 16
        });
        manualContent.Children.Add(manualOptions);
        leftCol.Children.Add(manualCard);

        Grid.SetColumn(leftCol, 0);
        Grid.SetColumn(rightCol, 1);
        grid.Children.Add(leftCol);
        grid.Children.Add(rightCol);
        panel.Children.Add(grid);
        return panel;
    }

    // ===================== 自瞄页（开关 / PID / 视频独立 / 目标与限制）====================
    private static readonly string[] PidAlgorithmNames =
    {
        "Whiz内置", "复杂模式", "动态阈值", "微分预测", "锁死PID", "自适应控制器", "增强型控制器+极简移动"
    };

    private static readonly string[] MultiKeyPriorityNames = { "最后按下优先", "最先按下优先", "列表顺序优先" };

    private UIElement BuildAimbotPanel()
    {
        var root = new Grid { Margin = new Thickness(12) };
        root.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        root.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        var leftCol = new StackPanel { Margin = new Thickness(0, 0, 8, 0) };
        var rightCol = new StackPanel { Margin = new Thickness(8, 0, 0, 0) };

        var swCard = CreateCard("开关");
        var swc = GetCardContent(swCard);
        swc.Children.Add(CreateToggleRow("显示 FOV", nameof(_plugin.ShowFov)));
        swc.Children.Add(CreateToggleRow("显示准心", nameof(_plugin.ShowCrosshair)));
        swc.Children.Add(CreateToggleRow("动态范围", nameof(_plugin.DynamicRangeEnabled)));
        var fixedR = new StackPanel();
        fixedR.Children.Add(CreateCompactSlider("自瞄范围(%)", nameof(_plugin.AimRangePercent), 10, 100, 0));
        fixedR.SetBinding(UIElement.VisibilityProperty, new Binding(nameof(_plugin.DynamicRangeEnabled))
        {
            Source = _plugin, Mode = BindingMode.OneWay, Converter = new InverseBoolToVisConverter()
        });
        swc.Children.Add(fixedR);
        var dynR = new StackPanel();
        dynR.Children.Add(CreateCompactSlider("动态最大 X(%)", nameof(_plugin.DynamicRangeMaxXPercent), 10, 100, 0));
        dynR.Children.Add(CreateCompactSlider("动态最大 Y(%)", nameof(_plugin.DynamicRangeMaxYPercent), 10, 100, 0));
        dynR.Children.Add(CreateCompactSlider("动态最小 X(%)", nameof(_plugin.DynamicRangeMinXPercent), 1, 100, 0));
        dynR.Children.Add(CreateCompactSlider("动态最小 Y(%)", nameof(_plugin.DynamicRangeMinYPercent), 1, 100, 0));
        dynR.Children.Add(CreateCompactSlider("恢复延迟(ms)", nameof(_plugin.DynamicRangeRecoverDelayMs), 0, 5000, 0));
        dynR.SetBinding(UIElement.VisibilityProperty, new Binding(nameof(_plugin.DynamicRangeEnabled)) { Source = _plugin, Mode = BindingMode.OneWay, Converter = new BoolToVisConverter() });
        swc.Children.Add(dynR);
        void AimKeyRow(string label, string prop)
        {
            swc.Children.Add(CreateLabel(label));
            var cb = CreateComboBox(_plugin.AimButtons);
            cb.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(prop));
            swc.Children.Add(cb);
        }
        AimKeyRow("自瞄按键 1", nameof(_plugin.AimKey));
        AimKeyRow("自瞄按键 2", nameof(_plugin.AimButton2));
        AimKeyRow("自瞄按键 3", nameof(_plugin.AimButton3));
        AimKeyRow("自瞄按键 4", nameof(_plugin.AimButton4));
        AimKeyRow("自瞄按键 5", nameof(_plugin.AimButton5));
        swc.Children.Add(CreateLabel("多键优先级"));
        var pri = CreateComboBox(MultiKeyPriorityNames);
        pri.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.AimMultiKeyPriorityMode)));
        swc.Children.Add(pri);
        swc.Children.Add(CreateToggleRow("统一参数", nameof(_plugin.AimUseUnifiedParams)));
        swc.Children.Add(CreateCompactSlider("瞄准延迟(ms)", nameof(_plugin.AimDelay), 0, 500, 0));
        swc.Children.Add(CreateToggleRow("动态延迟(±1~10ms)", nameof(_plugin.DynamicDelayEnabled)));
        swc.Children.Add(CreateCompactSlider("状态延迟(+0~N ms)", nameof(_plugin.StatusJitterMaxMs), 0, 10, 0));
        swc.Children.Add(CreateToggleRow("仅一步数", nameof(_plugin.OneStepOnly)));
        swc.Children.Add(new TextBlock
        {
            Text = "自瞄键 1～5：按住任一已绑定键生效。动态范围：同一目标稳定后收紧有效范围百分比。PID 算法名中非内置项仍使用同一套 PID 步进。",
            Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 0), LineHeight = 16
        });
        leftCol.Children.Add(swCard);

        var pidCard = CreateCard("PID 参数");
        var pidContent = GetCardContent(pidCard);
        pidContent.Children.Add(CreateToggleRow("启用 PID", nameof(_plugin.PidEnabled)));
        pidContent.Children.Add(CreateLabel("PID 算法"));
        var pidAlg = CreateComboBox(PidAlgorithmNames);
        pidAlg.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.PidAlgorithm)));
        pidContent.Children.Add(pidAlg);
        pidContent.Children.Add(CreateLabel("X 轴"));
        var xRow = new Grid { Margin = new Thickness(0, 0, 0, 4) };
        for (int i = 0; i < 3; i++) xRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        var kpX = CreateCompactSlider("P_X", nameof(_plugin.P_X), 0, 1, 3); Grid.SetColumn(kpX, 0); xRow.Children.Add(kpX);
        var kiX = CreateCompactSlider("I_X", nameof(_plugin.I_X), 0, 1, 3); kiX.Margin = new Thickness(6, 0, 0, 4); Grid.SetColumn(kiX, 1); xRow.Children.Add(kiX);
        var kdX = CreateCompactSlider("D_X", nameof(_plugin.D_X), 0, 1, 3); kdX.Margin = new Thickness(6, 0, 0, 4); Grid.SetColumn(kdX, 2); xRow.Children.Add(kdX);
        pidContent.Children.Add(xRow);
        pidContent.Children.Add(CreateLabel("Y 轴"));
        var yRow = new Grid { Margin = new Thickness(0, 0, 0, 4) };
        for (int i = 0; i < 3; i++) yRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        var kpY = CreateCompactSlider("P_Y", nameof(_plugin.P_Y), 0, 1, 3); Grid.SetColumn(kpY, 0); yRow.Children.Add(kpY);
        var kiY = CreateCompactSlider("I_Y", nameof(_plugin.I_Y), 0, 1, 3); kiY.Margin = new Thickness(6, 0, 0, 4); Grid.SetColumn(kiY, 1); yRow.Children.Add(kiY);
        var kdY = CreateCompactSlider("D_Y", nameof(_plugin.D_Y), 0, 1, 3); kdY.Margin = new Thickness(6, 0, 0, 4); Grid.SetColumn(kdY, 2); yRow.Children.Add(kdY);
        pidContent.Children.Add(yRow);
        pidContent.Children.Add(CreateCompactSlider("自适应强度", nameof(_plugin.AdaptiveStrength), 0, 1, 3));
        pidContent.Children.Add(CreateCompactSlider("速度补偿", nameof(_plugin.VelocityGain), 0, 1, 3));
        leftCol.Children.Add(pidCard);

        var vidCard = CreateCard("视频独立参数");
        var vidContent = GetCardContent(vidCard);
        vidContent.Children.Add(new TextBlock
        {
            Text = "当前参数选择：全局",
            Foreground = new SolidColorBrush(TextSecondary), FontSize = 11, Margin = new Thickness(0, 0, 0, 6)
        });
        vidContent.Children.Add(new TextBlock
        {
            Text = "当前为统一参数模式。关闭「统一参数」后由设备页手搓/独立键位表接管；算法表仍为本页全局一套。",
            Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, TextWrapping = TextWrapping.Wrap, LineHeight = 16
        });
        rightCol.Children.Add(vidCard);

        var tgtCard = CreateCard("目标与限制");
        var tgt = GetCardContent(tgtCard);
        tgt.Children.Add(CreateCompactSlider("瞄准点位置(0底~1顶)", nameof(_plugin.Location), 0, 1, 2));
        var stick = CreateCompactSlider("目标粘性(%)", nameof(_plugin.TargetStickiness), 0, 100, 0);
        stick.SetBinding(UIElement.IsEnabledProperty, new Binding(nameof(_plugin.KalmanTrackEnabled)) { Source = _plugin, Mode = BindingMode.OneWay, Converter = new BoolInvertConverter() });
        tgt.Children.Add(stick);
        tgt.Children.Add(CreateCompactSlider("最大移动像素", nameof(_plugin.MaxPixels), 1, 500, 0));
        tgt.Children.Add(CreateToggleRow("锁死加速", nameof(_plugin.LockOnEnabled)));
        tgt.Children.Add(CreateCompactSlider("锁死距离", nameof(_plugin.LockOnDistance), 1, 100, 0));
        tgt.Children.Add(CreateCompactSlider("锁死倍率", nameof(_plugin.LockOnMultiplier), 1, 10, 3));
        tgt.Children.Add(CreateToggleRow("防抖", nameof(_plugin.DebounceEnabled)));
        tgt.Children.Add(CreateCompactSlider("防抖阈值", nameof(_plugin.DebounceSize), 0, 50, 0));
        tgt.Children.Add(CreateToggleRow("亚像素累积", nameof(_plugin.SubPixelEnabled)));
        tgt.Children.Add(CreateToggleRow("跟踪启用", nameof(_plugin.PlanktonTrackEnabled)));
        var pl = new StackPanel();
        pl.Children.Add(CreateCompactSlider("目标切换冷却(ms)", nameof(_plugin.PlanktonSwitchCooldownMs), 0, 500, 0));
        pl.Children.Add(CreateCompactSlider("切换领先阈值(%)", nameof(_plugin.PlanktonSwitchLeadPercent), 0, 100, 0));
        pl.Children.Add(CreateToggleRow("单一目标模式", nameof(_plugin.PlanktonPreferNearest)));
        pl.Children.Add(CreateCompactSlider("最大丢失(帧)", nameof(_plugin.PlanktonMaxMissFrames), 0, 60, 0));
        pl.Children.Add(CreateCompactSlider("保持锁定(帧)", nameof(_plugin.PlanktonKeepLockedMiss), 0, 60, 0));
        pl.Children.Add(CreateCompactSlider("最小 IoU", nameof(_plugin.PlanktonMinIou), 0, 1, 3));
        pl.Children.Add(CreateCompactSlider("最大归一化距离", nameof(_plugin.PlanktonMaxNormDist), 0, 1, 3));
        pl.SetBinding(UIElement.VisibilityProperty, new Binding(nameof(_plugin.PlanktonTrackEnabled)) { Source = _plugin, Mode = BindingMode.OneWay, Converter = new BoolToVisConverter() });
        tgt.Children.Add(pl);
        rightCol.Children.Add(tgtCard);

        Grid.SetColumn(leftCol, 0);
        Grid.SetColumn(rightCol, 1);
        root.Children.Add(leftCol);
        root.Children.Add(rightCol);

        return root;
    }

    private StackPanel BuildMouseDeadzonePanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };
        var card = CreateCard("鼠标死区");
        var c = GetCardContent(card);
        c.Children.Add(CreateToggleRow("统一鼠标死区参数", nameof(_plugin.MouseDeadzoneUnified)));
        c.Children.Add(CreateToggleRow("启用鼠标死区", nameof(_plugin.MouseDeadzoneEnabled)));
        c.Children.Add(CreateLabel("死区模式"));
        var modes = new[] { "范围模式", "时间模式" };
        var modeCb = CreateComboBox(modes);
        modeCb.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.MouseDeadzoneMode)));
        c.Children.Add(modeCb);
        c.Children.Add(CreateCompactSlider("死区范围(最小%)", nameof(_plugin.MouseDeadzoneRangePercent), 1, 100, 0));
        c.Children.Add(CreateCompactSlider("时间模式延迟(ms)", nameof(_plugin.MouseDeadzoneTimeDelayMs), 0, 5000, 0));
        c.Children.Add(new TextBlock
        {
            Text = "范围模式：以检测框几何中心缩小矩形，准星落在内层即屏蔽物理鼠标（需盒端支持）。时间模式：过瞄准延迟后起算。",
            Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 0), LineHeight = 16
        });
        panel.Children.Add(card);
        return panel;
    }

    private StackPanel BuildRecoilPanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };
        var card = CreateCard("压枪");
        var c = GetCardContent(card);
        c.Children.Add(CreateToggleRow("压枪启用", nameof(_plugin.RecoilEnabled)));
        c.Children.Add(CreateToggleRow("弹道压枪(使用 Firearm 文件)", nameof(_plugin.RecoilUseFirearmFile)));
        c.Children.Add(CreateLabel("武器文件路径"));
        c.Children.Add(CreateTextBox(nameof(_plugin.RecoilFirearmFile)));
        c.Children.Add(CreateCompactSlider("压枪总长度(px)", nameof(_plugin.RecoilTotalLengthPx), 1, 5000, 0));
        c.Children.Add(CreateCompactSlider("压枪延迟(ms)", nameof(_plugin.RecoilDelayMs), 0, 2000, 0));
        c.Children.Add(CreateCompactSlider("压枪力度(px/帧)", nameof(_plugin.RecoilStrengthPxPerFrame), 0, 50, 2));
        c.Children.Add(CreateToggleRow("压枪目标判断", nameof(_plugin.RecoilOnlyWhenTargetLocked)));
        c.Children.Add(new TextBlock
        {
            Text = "压枪参数已保存；开火环补偿由后续版本接入。",
            Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 0), LineHeight = 16
        });
        panel.Children.Add(card);
        return panel;
    }

    private StackPanel BuildTriggerPanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };
        var card = CreateCard("扳机");
        var c = GetCardContent(card);
        c.Children.Add(CreateToggleRow("统一扳机参数", nameof(_plugin.TriggerUnifiedParams)));
        c.Children.Add(CreateToggleRow("扳机启用", nameof(_plugin.TriggerEnabled)));
        c.Children.Add(CreateCompactSlider("扳机范围(%)", nameof(_plugin.TriggerRangePercent), 1, 100, 0));
        c.Children.Add(CreateCompactSlider("冷却(ms)", nameof(_plugin.TriggerCooldownMs), 0, 2000, 0));
        c.Children.Add(new TextBlock
        {
            Text = "自动扳机参数已保存；命中区点射由后续版本接入。",
            Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 0), LineHeight = 16
        });
        panel.Children.Add(card);
        return panel;
    }

    private StackPanel BuildMultiFunctionPanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };
        var card = CreateCard("多功能");
        var c = GetCardContent(card);
        c.Children.Add(CreateToggleRow("多功能总开关", nameof(_plugin.FeatureMultiEnabled)));
        c.Children.Add(CreateToggleRow("启用卡尔曼+匈牙利追踪", nameof(_plugin.KalmanTrackEnabled)));
        c.Children.Add(CreateCompactSlider("最大丢失帧数", nameof(_plugin.KalmanMaxLostFrames), 1, 10, 0));
        c.Children.Add(CreateCompactSlider("最少命中帧数", nameof(_plugin.KalmanMinHits), 1, 5, 0));
        c.Children.Add(CreateCompactSlider("匹配距离阈值(px)", nameof(_plugin.KalmanMatchThresholdPx), 10, 300, 0));
        c.Children.Add(CreateCompactSlider("速度预测帧数(0=关闭)", nameof(_plugin.KalmanVelocityLeadFrames), 0, 3, 1));
        c.Children.Add(CreateLabel("卡尔曼噪声"));
        var kal = new Grid { Margin = new Thickness(0, 0, 0, 4) };
        kal.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        kal.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        var kq = CreateCompactSlider("过程噪声Q", nameof(_plugin.KalmanProcessNoiseQ), 0.001, 0.1, 3); Grid.SetColumn(kq, 0); kal.Children.Add(kq);
        var kr = CreateCompactSlider("测量噪声R", nameof(_plugin.KalmanMeasurementNoiseR), 0.01, 1.0, 2); kr.Margin = new Thickness(6, 0, 0, 4); Grid.SetColumn(kr, 1); kal.Children.Add(kr);
        c.Children.Add(kal);
        panel.Children.Add(card);
        return panel;
    }

    private StackPanel BuildDodgePanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };
        var card = CreateCard("自动闪避");
        var c = GetCardContent(card);
        c.Children.Add(CreateToggleRow("启用自动闪避", nameof(_plugin.FeatureDodgeEnabled)));
        c.Children.Add(new TextBlock
        {
            Text = "开关与参数已保存；体术逻辑由后续版本接入。",
            Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 0)
        });
        panel.Children.Add(card);
        return panel;
    }

    private StackPanel BuildEspPanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };
        var card = CreateCard("透视");
        var c = GetCardContent(card);
        c.Children.Add(CreateToggleRow("启用透视", nameof(_plugin.FeatureEspEnabled)));
        c.Children.Add(new TextBlock
        {
            Text = "开关已保存；绘制由后续版本接入。",
            Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 0)
        });
        panel.Children.Add(card);
        return panel;
    }

    // ===================== 准心找色页 =====================
    private StackPanel? _segListContainer; // 色段列表容器，用于动态刷新

    private StackPanel BuildCrosshairPanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };

        // 启用 + 状态
        var enableCard = CreateCard("准心找色");
        var enableContent = GetCardContent(enableCard);
        enableContent.Children.Add(CreateToggleRow("启用准心找色", nameof(_plugin.CrosshairFinderEnabled)));

        var statusRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 4, 0, 4) };
        var statusDot = new System.Windows.Shapes.Ellipse { Width = 10, Height = 10, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 6, 0) };
        statusDot.SetBinding(System.Windows.Shapes.Ellipse.FillProperty, new Binding(nameof(_plugin.CrosshairFoundStatus))
        {
            Source = _plugin, Mode = BindingMode.OneWay,
            Converter = new StringContainsBrushConverter("✓", ColorGreen, ColorRed)
        });
        statusRow.Children.Add(statusDot);
        var statusTxt = new TextBlock { Foreground = new SolidColorBrush(TextSecondary), FontSize = 11, VerticalAlignment = VerticalAlignment.Center };
        statusTxt.SetBinding(TextBlock.TextProperty, new Binding(nameof(_plugin.CrosshairFoundStatus)) { Source = _plugin, Mode = BindingMode.OneWay });
        statusRow.Children.Add(statusTxt);
        enableContent.Children.Add(statusRow);
        enableContent.Children.Add(new TextBlock
        {
            Text = "启用后自瞄以准星实际位置为基准计算偏移，天然抵消后坐力，无需开压枪",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10, TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 4, 0, 0), LineHeight = 16
        });
        panel.Children.Add(enableCard);

        // 扫描区域
        var scanCard = CreateCard("扫描区域");
        var scanContent = GetCardContent(scanCard);
        scanContent.Children.Add(CreateCompactSlider("找色半径(px)", nameof(_plugin.CrosshairScanRadius), 5, 200, 0));
        scanContent.Children.Add(CreateCompactSlider("最少匹配像素", nameof(_plugin.CrosshairMinMatchPixels), 1, 100, 0));
        scanContent.Children.Add(new TextBlock
        {
            Text = "找色半径：以屏幕中心为圆心，扫描半径内的像素，默认 30px（即 60×60 区域）\n最少匹配像素：低于此值视为未找到，防止噪点误触发，推荐 3~10",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10, TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 4, 0, 0), LineHeight = 16
        });
        panel.Children.Add(scanCard);

        // 色段管理
        var segCard = CreateCard("色段管理");
        var segContent = GetCardContent(segCard);

        // 第一行：吸色按钮 + 吸取后显示色块+HSV
        var pickRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 6) };

        // 吸色预览色块（吸取前隐藏）
        var pickedPreview = new Border
        {
            Width = 24, Height = 24,
            CornerRadius = new CornerRadius(3),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Margin = new Thickness(8, 0, 6, 0),
            Visibility = Visibility.Collapsed
        };
        var pickedHsvText = new TextBlock
        {
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 11,
            VerticalAlignment = VerticalAlignment.Center,
            Visibility = Visibility.Collapsed
        };

        // 应用到新色段按钮（吸取前隐藏）
        var applyBtn = new Button
        {
            Content = "应用到新色段",
            Background = new SolidColorBrush(AccentColor),
            Foreground = new SolidColorBrush(Colors.Black),
            BorderThickness = new Thickness(0),
            Padding = new Thickness(10, 4, 10, 4),
            FontSize = 11,
            FontWeight = FontWeights.SemiBold,
            Margin = new Thickness(8, 0, 0, 0),
            Cursor = System.Windows.Input.Cursors.Hand,
            Visibility = Visibility.Collapsed
        };

        var pickBtn = CreatePrimaryButton("吸取屏幕中心颜色", () =>
        {
            _plugin.PickCenterColor();
            if (_plugin.HasPickedColor)
            {
                var (r, g, b) = _plugin.PickedColorRgb;
                pickedPreview.Background = new SolidColorBrush(Color.FromRgb(r, g, b));
                pickedPreview.Visibility = Visibility.Visible;
                pickedHsvText.Text = _plugin.PickedColorHsv;
                pickedHsvText.Visibility = Visibility.Visible;
                applyBtn.Visibility = Visibility.Visible;
            }
        });
        pickBtn.Padding = new Thickness(12, 4, 12, 4);
        pickRow.Children.Add(pickBtn);
        pickRow.Children.Add(pickedPreview);
        pickRow.Children.Add(pickedHsvText);
        pickRow.Children.Add(applyBtn);
        segContent.Children.Add(pickRow);

        // 色段列表容器
        _segListContainer = new StackPanel { Margin = new Thickness(0, 4, 0, 4) };
        segContent.Children.Add(_segListContainer);

        // 手动添加 / 清空
        var btnRow = new WrapPanel { Margin = new Thickness(0, 4, 0, 0) };
        btnRow.Children.Add(CreateSmallButton("手动添加色段", () =>
        {
            _plugin.CrosshairSegments.Add(new VTXLib.Models.ColorSegment { Name = $"色段{_plugin.CrosshairSegments.Count + 1}" });
            RebuildSegmentList();
        }));
        btnRow.Children.Add(CreateSmallButton("清空所有色段", () =>
        {
            _plugin.CrosshairSegments.Clear();
            RebuildSegmentList();
        }));
        segContent.Children.Add(btnRow);

        segContent.Children.Add(new TextBlock
        {
            Text = "支持多色段，任一匹配即找到准星\n吸取颜色后自动加容差 H±10 S±30 V±30",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10, TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 8, 0, 0), LineHeight = 16
        });
        panel.Children.Add(segCard);

        // 应用按钮点击：创建色段并刷新列表
        applyBtn.Click += (_, _) =>
        {
            _plugin.ApplyPickedColor();
            RebuildSegmentList();
        };

        // 初始渲染已有色段
        RebuildSegmentList();

        // ── 开镜判断卡片 ──
        var scopeCard = CreateCard("开镜判断");
        var scopeContent = GetCardContent(scopeCard);
        scopeContent.Children.Add(CreateToggleRow("启用准心找色开镜判断", nameof(_plugin.ScopeCheckEnabled)));
        scopeContent.Children.Add(new TextBlock
        {
            Text = "启用后只有按住自瞄键时才进行找色偏移；松开键时基准回屏幕中心。\n不勾选则无论是否按键都持续找色。",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10, TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 2, 0, 0), LineHeight = 16
        });
        panel.Children.Add(scopeCard);

        return panel;
    }

    /// <summary>动态重建色段列表（支持折叠 + 颜色预览色块）</summary>
    private void RebuildSegmentList()
    {
        if (_segListContainer == null) return;
        _segListContainer.Children.Clear();

        var segments = _plugin.CrosshairSegments;
        for (int idx = 0; idx < segments.Count; idx++)
        {
            var seg = segments[idx];
            var capturedIdx = idx;

            var card = new Border
            {
                Background = new SolidColorBrush(ControlBg),
                BorderBrush = new SolidColorBrush(BorderColorVal),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(6),
                Margin = new Thickness(0, 0, 0, 6),
                ClipToBounds = true
            };
            var cardStack = new StackPanel();

            // ── 标题行（始终可见）──
            var headerBg = new Border
            {
                Background = new SolidColorBrush(Color.FromRgb(0x22, 0x22, 0x22)),
                Padding = new Thickness(10, 7, 10, 7),
                Cursor = System.Windows.Input.Cursors.Hand
            };
            var titleRow = new Grid();
            titleRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // 复选框
            titleRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // 颜色预览小块
            titleRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) }); // 名称
            titleRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // 折叠箭头
            titleRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // 删除

            // 启用复选框
            var cb = new CheckBox { IsChecked = seg.Enabled, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 8, 0) };
            cb.Checked   += (_, _) => seg.Enabled = true;
            cb.Unchecked += (_, _) => seg.Enabled = false;
            Grid.SetColumn(cb, 0);
            titleRow.Children.Add(cb);

            // 颜色预览小块（折叠时也可见）
            var miniPreview = new Border
            {
                Width = 16, Height = 16,
                CornerRadius = new CornerRadius(2),
                BorderBrush = new SolidColorBrush(BorderColorVal),
                BorderThickness = new Thickness(1),
                Background = new SolidColorBrush(HsvMidToRgb(seg)),
                Margin = new Thickness(0, 0, 8, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(miniPreview, 1);
            titleRow.Children.Add(miniPreview);

            // 名称输入框
            var nameBox = new TextBox
            {
                Text = seg.Name,
                Background = Brushes.Transparent,
                Foreground = new SolidColorBrush(TextPrimary),
                BorderThickness = new Thickness(0),
                FontSize = 12, FontWeight = FontWeights.SemiBold,
                Padding = new Thickness(0),
                VerticalAlignment = VerticalAlignment.Center
            };
            nameBox.LostFocus += (_, _) => seg.Name = nameBox.Text;
            // 阻止点击名称框时触发折叠
            nameBox.PreviewMouseDown += (_, e) => e.Handled = false;
            Grid.SetColumn(nameBox, 2);
            titleRow.Children.Add(nameBox);

            // 折叠箭头
            var arrowBtn = new TextBlock
            {
                Text = "▼",
                Foreground = new SolidColorBrush(TextSecondary),
                FontSize = 10,
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(8, 0, 8, 0),
                Cursor = System.Windows.Input.Cursors.Hand
            };
            Grid.SetColumn(arrowBtn, 3);
            titleRow.Children.Add(arrowBtn);

            // 删除按钮
            var delBtn = new Button
            {
                Content = "✕",
                Background = Brushes.Transparent,
                Foreground = new SolidColorBrush(ColorRed),
                BorderThickness = new Thickness(0),
                Padding = new Thickness(4, 0, 0, 0),
                FontSize = 12,
                Cursor = System.Windows.Input.Cursors.Hand,
                VerticalAlignment = VerticalAlignment.Center
            };
            delBtn.Click += (_, e) =>
            {
                e.Handled = true;
                _plugin.CrosshairSegments.RemoveAt(capturedIdx);
                RebuildSegmentList();
            };
            Grid.SetColumn(delBtn, 4);
            titleRow.Children.Add(delBtn);

            headerBg.Child = titleRow;
            cardStack.Children.Add(headerBg);

            // ── 详情面板（可折叠）──
            var detailPanel = new StackPanel
            {
                Margin = new Thickness(10, 8, 10, 10),
                Visibility = Visibility.Visible
            };

            // HSV 范围：3行
            (string label, string propMin, string propMax)[] hsvRows =
            {
                ("H（色相 0-360）", "HMin", "HMax"),
                ("S（饱和度 0-255）", "SMin", "SMax"),
                ("V（明度 0-255）", "VMin", "VMax"),
            };

            foreach (var (rowLabel, propMin, propMax) in hsvRows)
            {
                detailPanel.Children.Add(new TextBlock
                {
                    Text = rowLabel,
                    Foreground = new SolidColorBrush(TextSecondary),
                    FontSize = 10,
                    Margin = new Thickness(0, 4, 0, 2)
                });

                var hsvRow = new Grid { Margin = new Thickness(0, 0, 0, 2) };
                hsvRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                hsvRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

                var minStack = new StackPanel { Margin = new Thickness(0, 0, 4, 0) };
                minStack.Children.Add(new TextBlock { Text = "最小", Foreground = new SolidColorBrush(TextSecondary), FontSize = 9 });
                minStack.Children.Add(MakeHsvBox(seg, propMin));
                Grid.SetColumn(minStack, 0);
                hsvRow.Children.Add(minStack);

                var maxStack = new StackPanel { Margin = new Thickness(4, 0, 0, 0) };
                maxStack.Children.Add(new TextBlock { Text = "最大", Foreground = new SolidColorBrush(TextSecondary), FontSize = 9 });
                maxStack.Children.Add(MakeHsvBox(seg, propMax));
                Grid.SetColumn(maxStack, 1);
                hsvRow.Children.Add(maxStack);

                detailPanel.Children.Add(hsvRow);
            }

            // 颜色预览色块（大）
            var previewRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 8, 0, 0) };
            var previewBlock = new Border
            {
                Width = 36, Height = 22,
                CornerRadius = new CornerRadius(3),
                BorderBrush = new SolidColorBrush(BorderColorVal),
                BorderThickness = new Thickness(1),
                Margin = new Thickness(0, 0, 8, 0),
                Background = new SolidColorBrush(HsvMidToRgb(seg))
            };
            previewRow.Children.Add(previewBlock);
            previewRow.Children.Add(new TextBlock
            {
                Text = "颜色预览",
                Foreground = new SolidColorBrush(TextSecondary),
                FontSize = 10,
                VerticalAlignment = VerticalAlignment.Center
            });
            detailPanel.Children.Add(previewRow);

            cardStack.Children.Add(detailPanel);
            card.Child = cardStack;
            _segListContainer.Children.Add(card);

            // 折叠逻辑：点击标题行（非名称框、非删除按钮）切换
            bool expanded = true;
            void ToggleExpand()
            {
                expanded = !expanded;
                detailPanel.Visibility = expanded ? Visibility.Visible : Visibility.Collapsed;
                arrowBtn.Text = expanded ? "▼" : "▶";
            }
            headerBg.MouseLeftButtonUp += (_, e) =>
            {
                // 如果点的是名称框或删除按钮则不折叠
                if (e.OriginalSource is TextBox || e.OriginalSource is Button) return;
                ToggleExpand();
            };
            arrowBtn.MouseLeftButtonUp += (_, e) => { e.Handled = true; ToggleExpand(); };
        }
    }

    /// <summary>创建 HSV 数值输入框（双向绑定到 ColorSegment 属性）</summary>
    private TextBox MakeHsvBox(VTXLib.Models.ColorSegment seg, string propName)
    {
        var prop = typeof(VTXLib.Models.ColorSegment).GetProperty(propName)!;
        var tb = new TextBox
        {
            Text = $"{(float)prop.GetValue(seg)!:F0}",
            Background = new SolidColorBrush(Color.FromRgb(0x1E, 0x1E, 0x1E)),
            Foreground = new SolidColorBrush(AccentColor),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            FontSize = 11,
            Padding = new Thickness(4, 3, 4, 3),
            TextAlignment = TextAlignment.Center
        };
        tb.LostFocus += (_, _) =>
        {
            if (float.TryParse(tb.Text, out float v))
                prop.SetValue(seg, v);
        };
        return tb;
    }

    /// <summary>取色段 HSV 中值，转换为 WPF Color（用于颜色预览）</summary>
    private static Color HsvMidToRgb(VTXLib.Models.ColorSegment seg)
    {
        float h = (seg.HMin + seg.HMax) / 2f;
        float s = (seg.SMin + seg.SMax) / 2f / 255f;
        float v = (seg.VMin + seg.VMax) / 2f / 255f;

        // HSV → RGB
        float c = v * s;
        float x = c * (1f - MathF.Abs((h / 60f) % 2f - 1f));
        float m = v - c;
        float r1, g1, b1;
        if      (h < 60f)  { r1 = c; g1 = x; b1 = 0; }
        else if (h < 120f) { r1 = x; g1 = c; b1 = 0; }
        else if (h < 180f) { r1 = 0; g1 = c; b1 = x; }
        else if (h < 240f) { r1 = 0; g1 = x; b1 = c; }
        else if (h < 300f) { r1 = x; g1 = 0; b1 = c; }
        else               { r1 = c; g1 = 0; b1 = x; }
        return Color.FromRgb((byte)((r1 + m) * 255), (byte)((g1 + m) * 255), (byte)((b1 + m) * 255));
    }

    // ===================== 配置页 =====================
    private StackPanel BuildConfigPanel()
    {
        var panel = new StackPanel { Margin = new Thickness(12) };

        var cfgCard = CreateCard("配置管理");
        var cfgContent = GetCardContent(cfgCard);

        cfgContent.Children.Add(CreateLabel("配置文件列表"));
        var listBox = new ListBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Height = 130,
            Margin = new Thickness(0, 0, 0, 8)
        };
        listBox.SetBinding(ListBox.ItemsSourceProperty, new Binding(nameof(_plugin.ConfigFiles)) { Source = _plugin, Mode = BindingMode.OneWay });
        listBox.SetBinding(ListBox.SelectedItemProperty, CreateBinding(nameof(_plugin.CurrentConfigName)));
        cfgContent.Children.Add(listBox);

        var btnRow = new WrapPanel { Margin = new Thickness(0, 0, 0, 8) };
        btnRow.Children.Add(CreateSmallButton("加载", () => { if (listBox.SelectedItem is string n) _plugin.LoadConfigByName(n); }));
        btnRow.Children.Add(CreateSmallButton("保存", () => _plugin.SaveConfig()));
        btnRow.Children.Add(CreateSmallButton("删除", () => { if (listBox.SelectedItem is string n) _plugin.DeleteConfig(n); }));
        cfgContent.Children.Add(btnRow);

        cfgContent.Children.Add(CreateLabel("另存为"));
        var nameBox = new TextBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(6, 4, 6, 4),
            FontSize = 11,
            Margin = new Thickness(0, 0, 0, 6)
        };
        cfgContent.Children.Add(nameBox);
        cfgContent.Children.Add(CreateSmallButton("另存为", () =>
        {
            if (!string.IsNullOrWhiteSpace(nameBox.Text))
                _plugin.SaveConfigAs(nameBox.Text.Trim());
        }));

        panel.Children.Add(cfgCard);
        return panel;
    }


    // ===================== UI 辅助方法 =====================
    private Border CreateCard(string title)
    {
        var border = new Border
        {
            Background = new SolidColorBrush(BackgroundCard),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(6),
            Padding = new Thickness(12),
            Margin = new Thickness(0, 0, 0, 10)
        };
        var stack = new StackPanel();
        stack.Children.Add(new TextBlock
        {
            Text = title,
            Foreground = new SolidColorBrush(Color.FromRgb(0xD9, 0xC8, 0xFF)),
            FontSize = 13,
            FontWeight = FontWeights.SemiBold,
            Margin = new Thickness(0, 0, 0, 10)
        });
        stack.Children.Add(new StackPanel { Tag = "content" });
        border.Child = stack;
        return border;
    }

    private StackPanel GetCardContent(Border card) => (StackPanel)((StackPanel)card.Child).Children[1];

    private TextBlock CreateLabel(string text) => new()
    {
        Text = text,
        Foreground = new SolidColorBrush(TextSecondary),
        FontSize = 11,
        Margin = new Thickness(0, 4, 0, 2)
    };

    private ComboBox CreateComboBox(System.Collections.IEnumerable items)
    {
        var combo = new ComboBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(6, 4, 6, 4),
            FontSize = 11,
            Margin = new Thickness(0, 0, 0, 4)
        };
        combo.ItemsSource = items;
        return combo;
    }

    private TextBox CreateTextBox(string bindingPath)
    {
        var tb = new TextBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(6, 4, 6, 4),
            FontSize = 11,
            Margin = new Thickness(0, 0, 0, 4)
        };
        var b = CreateBinding(bindingPath);
        b.UpdateSourceTrigger = UpdateSourceTrigger.LostFocus;
        tb.SetBinding(TextBox.TextProperty, b);
        return tb;
    }

    private StackPanel CreateCompactSlider(string label, string bindingPath, double min, double max, int decimals)
    {
        var stack = new StackPanel { Margin = new Thickness(0, 0, 0, 4) };

        var header = new Grid();
        header.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        header.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

        header.Children.Add(new TextBlock
        {
            Text = label,
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            VerticalAlignment = VerticalAlignment.Center
        });

        var textBox = new TextBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(AccentColor),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            FontSize = 10,
            Width = 52,
            Padding = new Thickness(4, 2, 4, 2),
            TextAlignment = TextAlignment.Center
        };
        var tb = CreateBinding(bindingPath);
        tb.StringFormat = decimals > 0 ? $"F{decimals}" : "0";
        tb.UpdateSourceTrigger = UpdateSourceTrigger.LostFocus;
        textBox.SetBinding(TextBox.TextProperty, tb);
        Grid.SetColumn(textBox, 1);
        header.Children.Add(textBox);
        stack.Children.Add(header);

        var slider = new Slider
        {
            Minimum = min,
            Maximum = max,
            TickFrequency = decimals > 0 ? Math.Pow(10, -decimals) : 1,
            IsSnapToTickEnabled = decimals == 0,
            Margin = new Thickness(0, 2, 0, 0)
        };
        slider.SetBinding(Slider.ValueProperty, CreateBinding(bindingPath));
        stack.Children.Add(slider);

        return stack;
    }

    private StackPanel CreateToggleRow(string label, string bindingPath)
    {
        var row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 2, 0, 4) };
        var cb = new CheckBox { Foreground = new SolidColorBrush(TextPrimary), VerticalContentAlignment = VerticalAlignment.Center };
        cb.SetBinding(CheckBox.IsCheckedProperty, CreateBinding(bindingPath));
        row.Children.Add(cb);
        row.Children.Add(new TextBlock
        {
            Text = label,
            Foreground = new SolidColorBrush(TextPrimary),
            FontSize = 11,
            VerticalAlignment = VerticalAlignment.Center,
            Margin = new Thickness(6, 0, 0, 0)
        });
        return row;
    }

    private Border CreateButtonIndicator(string label, string bindingPath)
    {
        var border = new Border
        {
            Background = new SolidColorBrush(ControlBg),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(4),
            Padding = new Thickness(10, 4, 10, 4),
            Margin = new Thickness(0, 0, 6, 6)
        };
        var stack = new StackPanel { Orientation = Orientation.Horizontal };
        var dot = new Ellipse { Width = 8, Height = 8, Margin = new Thickness(0, 0, 5, 0) };
        dot.SetBinding(Ellipse.FillProperty, new Binding(bindingPath)
        {
            Source = _plugin, Mode = BindingMode.OneWay,
            Converter = new BoolToColorBrushConverter(ColorGreen, ColorRed)
        });
        stack.Children.Add(dot);
        stack.Children.Add(new TextBlock { Text = label, Foreground = new SolidColorBrush(TextSecondary), FontSize = 10 });
        border.Child = stack;
        return border;
    }

    private Button CreatePrimaryButton(string text, Action onClick)
    {
        var btn = new Button
        {
            Content = text,
            Background = new SolidColorBrush(AccentColor),
            Foreground = new SolidColorBrush(Colors.White),
            BorderThickness = new Thickness(0),
            Padding = new Thickness(14, 6, 14, 6),
            FontSize = 11,
            FontWeight = FontWeights.SemiBold,
            Margin = new Thickness(0, 0, 0, 0),
            Cursor = System.Windows.Input.Cursors.Hand
        };
        btn.Click += (_, _) => onClick();
        return btn;
    }

    private Button CreateSmallButton(string text, Action onClick)
    {
        var btn = new Button
        {
            Content = text,
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(Color.FromRgb(0xD5, 0xC6, 0xFF)),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(8, 3, 8, 3),
            FontSize = 10,
            Margin = new Thickness(0, 0, 6, 0),
            Cursor = System.Windows.Input.Cursors.Hand
        };
        btn.Click += (_, _) => onClick();
        return btn;
    }

    private Binding CreateBinding(string path) => new(path)
    {
        Source = _plugin,
        Mode = BindingMode.TwoWay,
        UpdateSourceTrigger = UpdateSourceTrigger.PropertyChanged
    };
}

// ===================== 转换器 =====================

/// <summary>Bool → SolidColorBrush（true=绿，false=红）</summary>
public class BoolToColorBrushConverter : System.Windows.Data.IValueConverter
{
    private readonly Color _trueColor;
    private readonly Color _falseColor;
    public BoolToColorBrushConverter(Color trueColor, Color falseColor)
    {
        _trueColor = trueColor;
        _falseColor = falseColor;
    }
    public object Convert(object v, Type t, object p, System.Globalization.CultureInfo c)
        => new SolidColorBrush(v is true ? _trueColor : _falseColor);
    public object ConvertBack(object v, Type t, object p, System.Globalization.CultureInfo c)
        => throw new NotImplementedException();
}

/// <summary>Bool → Visibility</summary>
public class BoolToVisConverter : System.Windows.Data.IValueConverter
{
    public object Convert(object v, Type t, object p, System.Globalization.CultureInfo c)
        => v is true ? Visibility.Visible : Visibility.Collapsed;
    public object ConvertBack(object v, Type t, object p, System.Globalization.CultureInfo c)
        => throw new NotImplementedException();
}

/// <summary>Bool 取反 → Visibility（true 时折叠）</summary>
public class InverseBoolToVisConverter : System.Windows.Data.IValueConverter
{
    public object Convert(object v, Type t, object p, System.Globalization.CultureInfo c)
        => v is true ? Visibility.Collapsed : Visibility.Visible;
    public object ConvertBack(object v, Type t, object p, System.Globalization.CultureInfo c)
        => throw new NotImplementedException();
}

/// <summary>Bool 取反（用于灰化互斥控件）</summary>
public class BoolInvertConverter : System.Windows.Data.IValueConverter
{
    public object Convert(object v, Type t, object p, System.Globalization.CultureInfo c)
        => v is true ? false : (object)true;
    public object ConvertBack(object v, Type t, object p, System.Globalization.CultureInfo c)
        => throw new NotImplementedException();
}

/// <summary>字符串包含指定子串时返回 trueColor，否则 falseColor（用于状态指示灯）</summary>
public class StringContainsBrushConverter : System.Windows.Data.IValueConverter
{
    private readonly string _keyword;
    private readonly Color _trueColor;
    private readonly Color _falseColor;
    public StringContainsBrushConverter(string keyword, Color trueColor, Color falseColor)
    {
        _keyword = keyword; _trueColor = trueColor; _falseColor = falseColor;
    }
    public object Convert(object v, Type t, object p, System.Globalization.CultureInfo c)
        => new SolidColorBrush(v is string s && s.Contains(_keyword) ? _trueColor : _falseColor);
    public object ConvertBack(object v, Type t, object p, System.Globalization.CultureInfo c)
        => throw new NotImplementedException();
}
