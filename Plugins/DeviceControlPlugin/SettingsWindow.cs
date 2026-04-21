using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Media;
using System.Windows.Shapes;

namespace DeviceControlPlugin;

/// <summary>
/// 设置窗口 - 纯代码创建，避免 XAML 资源问题
/// </summary>
public class SettingsWindow : Window
{
    private readonly DeviceControlPlugin _plugin;
    
    // 主题颜色 - 整体偏暗
    private static readonly Color AccentColor = Color.FromRgb(0x00, 0xD4, 0xAA);
    private static readonly Color BackgroundDark = Color.FromRgb(0x0D, 0x0D, 0x0D);
    private static readonly Color BackgroundLight = Color.FromRgb(0x1A, 0x1A, 0x1A);
    private static readonly Color BackgroundCard = Color.FromRgb(0x1E, 0x1E, 0x1E);
    private static readonly Color BorderColorVal = Color.FromRgb(0x33, 0x33, 0x33);
    private static readonly Color TextPrimary = Color.FromRgb(0xE0, 0xE0, 0xE0);
    private static readonly Color TextSecondary = Color.FromRgb(0x80, 0x80, 0x80);
    private static readonly Color ControlBg = Color.FromRgb(0x14, 0x14, 0x14);
    
    // UI 元素引用
    private Ellipse? _statusIndicator;
    private TextBlock? _statusText;
    private StackPanel? _devicePanel;
    private StackPanel? _aimbotPanel;
    private StackPanel? _recoilPanel;
    private StackPanel? _advancedPanel;
    private StackPanel? _classPanel;
    private StackPanel? _otherPanel;
    private StackPanel? _helpPanel;
    
    public SettingsWindow(DeviceControlPlugin plugin)
    {
        _plugin = plugin;
        DataContext = plugin;
        InitializeWindow();
        BuildUI();
        plugin.PropertyChanged += Plugin_PropertyChanged;
        UpdateConnectionStatus();
    }
    
    private void InitializeWindow()
    {
        Title = "设备控制 - 设置";
        Width = 520;
        Height = 700;
        WindowStartupLocation = WindowStartupLocation.CenterScreen;
        Background = new SolidColorBrush(BackgroundDark);
        ResizeMode = ResizeMode.CanResizeWithGrip;
        ShowInTaskbar = true;
        Topmost = true;
    }

    private void BuildUI()
    {
        var mainGrid = new Grid();
        mainGrid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
        mainGrid.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
        
        var statusBar = BuildStatusBar();
        Grid.SetRow(statusBar, 0);
        mainGrid.Children.Add(statusBar);
        
        var tabControl = BuildTabControl();
        Grid.SetRow(tabControl, 1);
        mainGrid.Children.Add(tabControl);
        
        Content = mainGrid;
        
        BuildDevicePanel();
        BuildAimbotPanel();
        BuildRecoilPanel();
        BuildAdvancedPanel();
        BuildClassPanel();
        BuildOtherPanel();
        BuildHelpPanel();
    }

    private Border BuildStatusBar()
    {
        var border = new Border { Background = new SolidColorBrush(BackgroundLight), Padding = new Thickness(16, 12, 16, 12) };
        var grid = new Grid();
        grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        grid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        
        var leftPanel = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
        _statusIndicator = new Ellipse { Width = 10, Height = 10, Fill = new SolidColorBrush(Color.FromRgb(0xFF, 0x66, 0x66)), Margin = new Thickness(0, 0, 8, 0) };
        leftPanel.Children.Add(_statusIndicator);
        _statusText = new TextBlock { Text = "未连接", Foreground = new SolidColorBrush(TextSecondary), FontSize = 12 };
        leftPanel.Children.Add(_statusText);
        grid.Children.Add(leftPanel);
        
        var rightPanel = new StackPanel { Orientation = Orientation.Horizontal };
        Grid.SetColumn(rightPanel, 1);
        var aimToggle = new CheckBox { Content = "自瞄", Foreground = new SolidColorBrush(Colors.White), Margin = new Thickness(0, 0, 12, 0) };
        aimToggle.SetBinding(CheckBox.IsCheckedProperty, new System.Windows.Data.Binding(nameof(_plugin.AimEnabled)) { Source = _plugin, Mode = System.Windows.Data.BindingMode.TwoWay });
        rightPanel.Children.Add(aimToggle);
        rightPanel.Children.Add(new TextBlock { Text = "DEL切换", Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, VerticalAlignment = VerticalAlignment.Center });
        grid.Children.Add(rightPanel);
        
        border.Child = grid;
        return border;
    }
    
    private TabControl BuildTabControl()
    {
        var tabControl = new TabControl 
        { 
            Background = new SolidColorBrush(BackgroundDark), 
            BorderThickness = new Thickness(0),
            Padding = new Thickness(0)
        };
        
        // 创建 TabItem 样式，使用 ControlTemplate 完全控制外观
        var tabStyle = new Style(typeof(TabItem));
        
        // 创建 ControlTemplate
        var template = new ControlTemplate(typeof(TabItem));
        
        // 模板内容：Border 包含 ContentPresenter
        var borderFactory = new FrameworkElementFactory(typeof(Border));
        borderFactory.Name = "Border";
        borderFactory.SetValue(Border.BackgroundProperty, new SolidColorBrush(BackgroundDark));
        borderFactory.SetValue(Border.PaddingProperty, new Thickness(14, 8, 14, 8));
        borderFactory.SetValue(Border.MarginProperty, new Thickness(0, 0, 2, 0));
        borderFactory.SetValue(Border.CornerRadiusProperty, new CornerRadius(4, 4, 0, 0));
        
        var contentFactory = new FrameworkElementFactory(typeof(ContentPresenter));
        contentFactory.Name = "ContentSite";
        contentFactory.SetValue(ContentPresenter.ContentSourceProperty, "Header");
        contentFactory.SetValue(ContentPresenter.HorizontalAlignmentProperty, HorizontalAlignment.Center);
        contentFactory.SetValue(ContentPresenter.VerticalAlignmentProperty, VerticalAlignment.Center);
        
        borderFactory.AppendChild(contentFactory);
        template.VisualTree = borderFactory;
        
        // 触发器：选中状态
        var selectedTrigger = new Trigger { Property = TabItem.IsSelectedProperty, Value = true };
        selectedTrigger.Setters.Add(new Setter(Border.BackgroundProperty, new SolidColorBrush(BackgroundCard), "Border"));
        selectedTrigger.Setters.Add(new Setter(TextElement.ForegroundProperty, new SolidColorBrush(AccentColor)));
        template.Triggers.Add(selectedTrigger);
        
        // 触发器：鼠标悬停（未选中时）
        var hoverTrigger = new MultiTrigger();
        hoverTrigger.Conditions.Add(new Condition(TabItem.IsMouseOverProperty, true));
        hoverTrigger.Conditions.Add(new Condition(TabItem.IsSelectedProperty, false));
        hoverTrigger.Setters.Add(new Setter(Border.BackgroundProperty, new SolidColorBrush(BackgroundLight), "Border"));
        hoverTrigger.Setters.Add(new Setter(TextElement.ForegroundProperty, new SolidColorBrush(TextPrimary)));
        template.Triggers.Add(hoverTrigger);
        
        tabStyle.Setters.Add(new Setter(TabItem.TemplateProperty, template));
        tabStyle.Setters.Add(new Setter(TabItem.ForegroundProperty, new SolidColorBrush(TextSecondary)));
        tabStyle.Setters.Add(new Setter(TabItem.FontSizeProperty, 12.0));
        
        _devicePanel = new StackPanel();
        var deviceScroll = new ScrollViewer { Content = _devicePanel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(16), Background = new SolidColorBrush(BackgroundDark) };
        var deviceTab = new TabItem { Header = "移动", Content = deviceScroll, Style = tabStyle };
        tabControl.Items.Add(deviceTab);
        
        _aimbotPanel = new StackPanel();
        var aimbotScroll = new ScrollViewer { Content = _aimbotPanel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(16), Background = new SolidColorBrush(BackgroundDark) };
        var aimbotTab = new TabItem { Header = "自瞄", Content = aimbotScroll, Style = tabStyle };
        tabControl.Items.Add(aimbotTab);
        
        _recoilPanel = new StackPanel();
        var recoilScroll = new ScrollViewer { Content = _recoilPanel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(16), Background = new SolidColorBrush(BackgroundDark) };
        var recoilTab = new TabItem { Header = "压枪", Content = recoilScroll, Style = tabStyle };
        tabControl.Items.Add(recoilTab);
        
        _advancedPanel = new StackPanel();
        var advancedScroll = new ScrollViewer { Content = _advancedPanel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(16), Background = new SolidColorBrush(BackgroundDark) };
        var advancedTab = new TabItem { Header = "高级", Content = advancedScroll, Style = tabStyle };
        tabControl.Items.Add(advancedTab);
        
        _classPanel = new StackPanel();
        var classScroll = new ScrollViewer { Content = _classPanel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(16), Background = new SolidColorBrush(BackgroundDark) };
        var classTab = new TabItem { Header = "类别", Content = classScroll, Style = tabStyle };
        tabControl.Items.Add(classTab);
        
        _otherPanel = new StackPanel();
        var otherScroll = new ScrollViewer { Content = _otherPanel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(16), Background = new SolidColorBrush(BackgroundDark) };
        var otherTab = new TabItem { Header = "其它", Content = otherScroll, Style = tabStyle };
        tabControl.Items.Add(otherTab);
        
        _helpPanel = new StackPanel();
        var helpScroll = new ScrollViewer { Content = _helpPanel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(16), Background = new SolidColorBrush(BackgroundDark) };
        var helpTab = new TabItem { Header = "说明", Content = helpScroll, Style = tabStyle };
        tabControl.Items.Add(helpTab);
        
        return tabControl;
    }

    #region 移动页面
    private void BuildDevicePanel()
    {
        if (_devicePanel == null) return;
        
        var deviceCard = CreateCard("设备连接");
        var deviceStack = GetCardContent(deviceCard);
        
        deviceStack.Children.Add(CreateLabel("设备类型"));
        var typeCombo = CreateComboBox(_plugin.DeviceTypes);
        typeCombo.SetBinding(ComboBox.SelectedItemProperty, CreateBinding(nameof(_plugin.SelectedDeviceType)));
        deviceStack.Children.Add(typeCombo);
        
        // COM端口设置
        var comPanel = new StackPanel { Margin = new Thickness(0, 8, 0, 0) };
        comPanel.SetBinding(VisibilityProperty, CreateBindingWithConverter(nameof(_plugin.IsSerialDevice), new BoolToVisConverter()));
        var comRow = CreateRow(2);
        AddToRow(comRow, 0, CreateLabeledComboBox("COM端口", _plugin.AvailableComPorts, nameof(_plugin.SelectedComPort)));
        AddToRow(comRow, 1, CreateCompactSlider("波特率", nameof(_plugin.BaudRate), 9600, 921600, 0));
        comPanel.Children.Add(comRow);
        var refreshBtn = CreateButton("刷新端口", () => _plugin.RefreshComPorts());
        refreshBtn.Margin = new Thickness(0, 8, 0, 0);
        comPanel.Children.Add(refreshBtn);
        deviceStack.Children.Add(comPanel);
        
        // Net设备设置
        var netPanel = new StackPanel { Margin = new Thickness(0, 8, 0, 0) };
        netPanel.SetBinding(VisibilityProperty, CreateBindingWithConverter(nameof(_plugin.IsNetDevice), new BoolToVisConverter()));
        var netRow = CreateRow(3);
        AddToRow(netRow, 0, CreateCompactTextBox("IP", nameof(_plugin.NetIP)));
        AddToRow(netRow, 1, CreateCompactTextBox("端口", nameof(_plugin.NetPort)));
        AddToRow(netRow, 2, CreateCompactTextBox("UUID", nameof(_plugin.NetUUID)));
        netPanel.Children.Add(netRow);
        deviceStack.Children.Add(netPanel);
        
        // DhzBox设置
        var dhzPanel = new StackPanel { Margin = new Thickness(0, 8, 0, 0) };
        dhzPanel.SetBinding(VisibilityProperty, CreateBindingWithConverter(nameof(_plugin.IsDhzDevice), new BoolToVisConverter()));
        var dhzRow = CreateRow(2);
        AddToRow(dhzRow, 0, CreateCompactTextBox("IP", nameof(_plugin.DhzIP)));
        AddToRow(dhzRow, 1, CreateCompactSlider("端口", nameof(_plugin.DhzPort), 1, 65535, 0));
        dhzPanel.Children.Add(dhzRow);
        deviceStack.Children.Add(dhzPanel);
        
        // 连接按钮
        var btnPanel = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 12, 0, 0) };
        var connectBtn = CreatePrimaryButton("连接设备", () => _plugin.ToggleConnection());
        connectBtn.SetBinding(Button.ContentProperty, new System.Windows.Data.Binding(nameof(_plugin.ConnectButtonText)) { Source = _plugin, Mode = System.Windows.Data.BindingMode.OneWay });
        btnPanel.Children.Add(connectBtn);
        var testBtn = CreateButton("测试移动", () => _plugin.TestMove());
        testBtn.Margin = new Thickness(8, 0, 0, 0);
        btnPanel.Children.Add(testBtn);
        deviceStack.Children.Add(btnPanel);
        
        _devicePanel.Children.Add(deviceCard);
        
        // 按键状态
        var statusCard = CreateCard("按键状态");
        var statusStack = GetCardContent(statusCard);
        var btnStatusPanel = new WrapPanel();
        btnStatusPanel.Children.Add(CreateButtonIndicator("左键", nameof(_plugin.LeftButtonDown)));
        btnStatusPanel.Children.Add(CreateButtonIndicator("右键", nameof(_plugin.RightButtonDown)));
        btnStatusPanel.Children.Add(CreateButtonIndicator("中键", nameof(_plugin.MiddleButtonDown)));
        btnStatusPanel.Children.Add(CreateButtonIndicator("侧键1", nameof(_plugin.Side1ButtonDown)));
        btnStatusPanel.Children.Add(CreateButtonIndicator("侧键2", nameof(_plugin.Side2ButtonDown)));
        statusStack.Children.Add(btnStatusPanel);
        _devicePanel.Children.Add(statusCard);
    }
    #endregion

    #region 自瞄页面
    private void BuildAimbotPanel()
    {
        if (_aimbotPanel == null) return;
        
        // 独立参数提示
        var hintCard = new Border
        {
            Background = new SolidColorBrush(Color.FromRgb(0x1A, 0x1A, 0x0A)),
            BorderBrush = new SolidColorBrush(Color.FromRgb(0x80, 0x80, 0x00)),
            BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(4),
            Padding = new Thickness(10, 8, 10, 8),
            Margin = new Thickness(0, 0, 0, 10)
        };
        hintCard.SetBinding(VisibilityProperty, CreateBindingWithConverter(nameof(_plugin.UseIndependentParams), new BoolToVisConverter()));
        hintCard.Child = new TextBlock
        {
            Text = "⚠ 已启用独立参数模式，以下为统一参数（仅供参考）。请在「其它」页面配置各按键的独立参数。",
            Foreground = new SolidColorBrush(Color.FromRgb(0xCC, 0xCC, 0x66)),
            FontSize = 11,
            TextWrapping = TextWrapping.Wrap
        };
        _aimbotPanel.Children.Add(hintCard);
        
        // 触发按键 - 两列
        var triggerCard = CreateCard("触发设置");
        var triggerStack = GetCardContent(triggerCard);
        var triggerRow = CreateRow(2);
        AddToRow(triggerRow, 0, CreateLabeledComboBox("触发按键1", _plugin.AimButtons, nameof(_plugin.AimButton), true));
        AddToRow(triggerRow, 1, CreateLabeledComboBox("触发按键2", _plugin.AimButtons, nameof(_plugin.AimButton2), true));
        triggerStack.Children.Add(triggerRow);
        _aimbotPanel.Children.Add(triggerCard);
        
        // PID参数 - 紧凑布局
        var pidCard = CreateCard("PID参数");
        var pidStack = GetCardContent(pidCard);
        pidStack.Children.Add(CreateToggleRow("启用PID控制", nameof(_plugin.PidEnabled)));
        
        // X轴 P I D 一行
        pidStack.Children.Add(CreateLabel("X轴"));
        var pidXRow = CreateRow(3);
        AddToRow(pidXRow, 0, CreateCompactSlider("P", nameof(_plugin.P_X), 0, 1, 3));
        AddToRow(pidXRow, 1, CreateCompactSlider("I", nameof(_plugin.I_X), 0, 1, 3));
        AddToRow(pidXRow, 2, CreateCompactSlider("D", nameof(_plugin.D_X), 0, 1, 3));
        pidStack.Children.Add(pidXRow);
        
        // Y轴 P I D 一行
        pidStack.Children.Add(CreateLabel("Y轴"));
        var pidYRow = CreateRow(3);
        AddToRow(pidYRow, 0, CreateCompactSlider("P", nameof(_plugin.P_Y), 0, 1, 3));
        AddToRow(pidYRow, 1, CreateCompactSlider("I", nameof(_plugin.I_Y), 0, 1, 3));
        AddToRow(pidYRow, 2, CreateCompactSlider("D", nameof(_plugin.D_Y), 0, 1, 3));
        pidStack.Children.Add(pidYRow);
        
        // 自适应和速度补偿一行
        var adaptRow = CreateRow(2);
        AddToRow(adaptRow, 0, CreateCompactSlider("自适应", nameof(_plugin.AdaptiveStrength), 0, 1, 2));
        AddToRow(adaptRow, 1, CreateCompactSlider("速度补偿", nameof(_plugin.VelocityGain), 0, 1, 2));
        pidStack.Children.Add(adaptRow);
        _aimbotPanel.Children.Add(pidCard);
        
        // 限制参数
        var limitCard = CreateCard("限制参数");
        var limitStack = GetCardContent(limitCard);
        var limitRow1 = CreateRow(3);
        AddToRow(limitRow1, 0, CreateCompactSlider("最大像素", nameof(_plugin.MaxPixels), 1, 100, 0));
        AddToRow(limitRow1, 1, CreateCompactSlider("有效范围%", nameof(_plugin.EffectiveRangePercent), 10, 100, 0));
        AddToRow(limitRow1, 2, CreateCompactSlider("目标粘性%", nameof(_plugin.TargetStickiness), 0, 100, 0));
        limitStack.Children.Add(limitRow1);
        
        var limitRow2 = CreateRow(2);
        AddToRow(limitRow2, 0, CreateCompactSlider("Y轴偏移", nameof(_plugin.Location), 0, 1, 2));
        AddToRow(limitRow2, 1, CreateCompactSlider("防抖阈值", nameof(_plugin.DebounceSize), 0, 50, 0));
        limitStack.Children.Add(limitRow2);
        
        var toggleRow = CreateRow(2);
        AddToRow(toggleRow, 0, CreateToggleRow("启用亚像素", nameof(_plugin.SubPixelEnabled)));
        AddToRow(toggleRow, 1, CreateToggleRow("启用防抖", nameof(_plugin.DebounceEnabled)));
        limitStack.Children.Add(toggleRow);
        _aimbotPanel.Children.Add(limitCard);
        
        // 锁死参数
        var lockCard = CreateCard("锁死参数");
        var lockStack = GetCardContent(lockCard);
        lockStack.Children.Add(CreateToggleRow("启用锁死", nameof(_plugin.LockOnEnabled)));
        var lockRow = CreateRow(2);
        AddToRow(lockRow, 0, CreateCompactSlider("锁死距离", nameof(_plugin.LockOnDistance), 1, 50, 0));
        AddToRow(lockRow, 1, CreateCompactSlider("锁死倍率", nameof(_plugin.LockOnMultiplier), 1, 10, 1));
        lockStack.Children.Add(lockRow);
        _aimbotPanel.Children.Add(lockCard);
        
        // Y轴解锁
        var unlockCard = CreateCard("Y轴解锁");
        var unlockStack = GetCardContent(unlockCard);
        var unlockRow = CreateRow(2);
        AddToRow(unlockRow, 0, CreateToggleRow("启用Y轴解锁", nameof(_plugin.UnlockYEnabled)));
        AddToRow(unlockRow, 1, CreateCompactSlider("解锁延迟ms", nameof(_plugin.UnlockYDelay), 0, 1000, 0));
        unlockStack.Children.Add(unlockRow);
        _aimbotPanel.Children.Add(unlockCard);
    }
    #endregion

    #region 压枪页面
    private void BuildRecoilPanel()
    {
        if (_recoilPanel == null) return;
        
        // 压枪设置
        var mainCard = CreateCard("压枪设置");
        var mainStack = GetCardContent(mainCard);
        mainStack.Children.Add(CreateToggleRow("启用压枪", nameof(_plugin.RecoilEnabled)));
        
        var modeRow = CreateRow(2);
        AddToRow(modeRow, 0, CreateLabeledComboBox("压枪模式", _plugin.RecoilModes, nameof(_plugin.RecoilMode), true));
        AddToRow(modeRow, 1, CreateLabeledComboBox("触发按键", _plugin.AimButtons, nameof(_plugin.RecoilButton), true));
        mainStack.Children.Add(modeRow);
        
        mainStack.Children.Add(CreateLabel("触发模式"));
        var triggerCombo = CreateComboBox(_plugin.RecoilTriggerModes);
        triggerCombo.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.RecoilTriggerMode)));
        mainStack.Children.Add(triggerCombo);
        _recoilPanel.Children.Add(mainCard);
        
        // 压枪参数
        var paramCard = CreateCard("压枪参数");
        var paramStack = GetCardContent(paramCard);
        var paramRow1 = CreateRow(2);
        AddToRow(paramRow1, 0, CreateCompactSlider("压枪速度", nameof(_plugin.RecoilSpeed), 0.1, 20, 1));
        AddToRow(paramRow1, 1, CreateCompactSlider("启动延迟ms", nameof(_plugin.RecoilStartDelay), 0, 500, 0));
        paramStack.Children.Add(paramRow1);
        var paramRow2 = CreateRow(2);
        AddToRow(paramRow2, 0, CreateCompactSlider("首发下拉", nameof(_plugin.RecoilFirstPull), 0, 50, 1));
        AddToRow(paramRow2, 1, CreateCompactSlider("首发时长ms", nameof(_plugin.RecoilFirstDuration), 0, 500, 0));
        paramStack.Children.Add(paramRow2);
        _recoilPanel.Children.Add(paramCard);
        
        // Lua脚本
        var luaCard = CreateCard("Lua脚本");
        var luaStack = GetCardContent(luaCard);
        luaStack.Children.Add(CreateLabel("脚本文件"));
        var scriptCombo = CreateComboBox(_plugin.LuaScripts);
        scriptCombo.SetBinding(ComboBox.SelectedItemProperty, CreateBinding(nameof(_plugin.SelectedLuaScript)));
        luaStack.Children.Add(scriptCombo);
        
        var scriptBtnPanel = new WrapPanel { Margin = new Thickness(0, 8, 0, 0) };
        scriptBtnPanel.Children.Add(CreateSmallButton("刷新", () => _plugin.RefreshLuaScripts()));
        scriptBtnPanel.Children.Add(CreateSmallButton("加载", () => _plugin.LoadLuaScript(_plugin.SelectedLuaScript)));
        scriptBtnPanel.Children.Add(CreateSmallButton("卸载", () => _plugin.UnloadLuaScript()));
        scriptBtnPanel.Children.Add(CreateSmallButton("打开目录", () => _plugin.OpenScriptsFolder()));
        luaStack.Children.Add(scriptBtnPanel);
        
        var statusLabel = new TextBlock { Foreground = new SolidColorBrush(TextSecondary), FontSize = 10, Margin = new Thickness(0, 6, 0, 0) };
        statusLabel.SetBinding(TextBlock.TextProperty, new System.Windows.Data.Binding(nameof(_plugin.LuaScriptStatus)) { Source = _plugin, Mode = System.Windows.Data.BindingMode.OneWay });
        luaStack.Children.Add(statusLabel);
        luaStack.Children.Add(CreateCompactSlider("射击间隔ms", nameof(_plugin.RecoilShotInterval), 10, 500, 0));
        _recoilPanel.Children.Add(luaCard);
    }
    #endregion

    #region 高级页面
    private void BuildAdvancedPanel()
    {
        if (_advancedPanel == null) return;
        
        // 扳机设置
        var triggerCard = CreateCard("扳机设置");
        var triggerStack = GetCardContent(triggerCard);
        triggerStack.Children.Add(CreateLabel("扳机按键"));
        var triggerCombo = CreateComboBox(_plugin.AimButtons);
        triggerCombo.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.TriggerButton)));
        triggerStack.Children.Add(triggerCombo);
        
        var triggerRow1 = CreateRow(2);
        AddToRow(triggerRow1, 0, CreateCompactSlider("触发间隔ms", nameof(_plugin.TriggerInterval), 10, 1000, 0));
        AddToRow(triggerRow1, 1, CreateCompactSlider("首次延迟ms", nameof(_plugin.TriggerFirstDelay), 0, 500, 0));
        triggerStack.Children.Add(triggerRow1);
        
        // 提示：阈值在类别管理中设置
        triggerStack.Children.Add(new TextBlock
        {
            Text = "💡 开枪阈值请在「类别」页面为每个类别单独设置",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            Margin = new Thickness(0, 6, 0, 0),
            TextWrapping = TextWrapping.Wrap
        });
        _advancedPanel.Children.Add(triggerCard);
        
        // 背闪设置
        var flashCard = CreateCard("背闪设置");
        var flashStack = GetCardContent(flashCard);
        var flashRow1 = CreateRow(2);
        AddToRow(flashRow1, 0, CreateToggleRow("启用背闪", nameof(_plugin.FlashEnabled)));
        AddToRow(flashRow1, 1, CreateToggleRow("自动回移", nameof(_plugin.FlashAutoReturn)));
        flashStack.Children.Add(flashRow1);
        
        // 背闪类别选择
        var flashClassRow = CreateRow(2);
        var flashClassStack = new StackPanel();
        flashClassStack.Children.Add(CreateLabel("触发类别"));
        var flashClassCombo = new ComboBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(6, 4, 6, 4),
            FontSize = 11,
            Margin = new Thickness(0, 0, 0, 4)
        };
        flashClassCombo.ItemsSource = _plugin.ClassNamesForDisplay;
        flashClassCombo.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.FlashClassId)));
        flashClassStack.Children.Add(flashClassCombo);
        AddToRow(flashClassRow, 0, flashClassStack);
        
        var flashDirStack = new StackPanel();
        flashDirStack.Children.Add(CreateLabel("背闪方向"));
        var dirCombo = CreateComboBox(_plugin.FlashDirectionModes);
        dirCombo.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.FlashDirectionMode)));
        flashDirStack.Children.Add(dirCombo);
        AddToRow(flashClassRow, 1, flashDirStack);
        flashStack.Children.Add(flashClassRow);
        
        var flashRow2 = CreateRow(3);
        AddToRow(flashRow2, 0, CreateCompactSlider("背闪距离", nameof(_plugin.FlashDistance), 0, 2000, 0));
        AddToRow(flashRow2, 1, CreateCompactSlider("回移延迟ms", nameof(_plugin.FlashReturnDelay), 0, 2000, 0));
        AddToRow(flashRow2, 2, CreateCompactSlider("冷却时间ms", nameof(_plugin.FlashCooldown), 0, 5000, 0));
        flashStack.Children.Add(flashRow2);
        _advancedPanel.Children.Add(flashCard);
    }
    #endregion

    #region 类别页面
    private void BuildClassPanel()
    {
        if (_classPanel == null) return;
        
        var selectCard = CreateCard("类别配置");
        var selectStack = GetCardContent(selectCard);
        
        selectStack.Children.Add(CreateLabel("选择类别"));
        var classCombo = new ComboBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(8, 6, 8, 6),
            FontSize = 12,
            Margin = new Thickness(0, 0, 0, 8)
        };
        // 使用 ObservableCollection 绑定，自动响应模型加载
        classCombo.ItemsSource = _plugin.ClassNamesForDisplay;
        classCombo.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.SelectedClassIndex)));
        selectStack.Children.Add(classCombo);
        
        // 等待模型加载提示
        var waitingText = new TextBlock 
        { 
            Text = "等待模型加载...", 
            Foreground = new SolidColorBrush(TextSecondary), 
            FontSize = 11 
        };
        waitingText.SetBinding(VisibilityProperty, new System.Windows.Data.Binding(nameof(_plugin.ClassNamesForDisplay) + ".Count")
        {
            Source = _plugin,
            Converter = new CountToVisibilityConverter(),
            Mode = System.Windows.Data.BindingMode.OneWay
        });
        selectStack.Children.Add(waitingText);
        
        // 类别配置面板（当有类别时显示）
        var configPanel = new StackPanel();
        configPanel.SetBinding(VisibilityProperty, new System.Windows.Data.Binding(nameof(_plugin.ClassNamesForDisplay) + ".Count")
        {
            Source = _plugin,
            Converter = new CountToVisibilityConverterInverse(),
            Mode = System.Windows.Data.BindingMode.OneWay
        });
        
        configPanel.Children.Add(CreateToggleRow("启用此类别", nameof(_plugin.SelectedClassEnabled)));
        
        var classRow = CreateRow(2);
        AddToRow(classRow, 0, CreateCompactSlider("优先级", nameof(_plugin.SelectedClassPriority), 0, 10, 0));
        AddToRow(classRow, 1, CreateCompactSlider("默认Y轴偏移", nameof(_plugin.SelectedClassLocation), 0, 1, 2));
        configPanel.Children.Add(classRow);
        
        // 按键独立Y轴偏移
        configPanel.Children.Add(CreateToggleRow("按键独立Y轴偏移", nameof(_plugin.SelectedClassUseButtonLocations)));
        
        // 按键独立Y轴设置面板
        var buttonLocationPanel = new StackPanel { Margin = new Thickness(0, 4, 0, 0) };
        buttonLocationPanel.SetBinding(VisibilityProperty, CreateBindingWithConverter(nameof(_plugin.SelectedClassUseButtonLocations), new BoolToVisConverter()));
        
        var buttonLocRow = CreateRow(3);
        AddToRow(buttonLocRow, 0, CreateCompactSlider("按键1 Y轴", nameof(_plugin.SelectedClassLocationButton1), 0, 1, 2));
        AddToRow(buttonLocRow, 1, CreateCompactSlider("按键2 Y轴", nameof(_plugin.SelectedClassLocationButton2), 0, 1, 2));
        AddToRow(buttonLocRow, 2, CreateCompactSlider("扳机 Y轴", nameof(_plugin.SelectedClassLocationTrigger), 0, 1, 2));
        buttonLocationPanel.Children.Add(buttonLocRow);
        
        buttonLocationPanel.Children.Add(new TextBlock
        {
            Text = "💡 开启后可为不同按键设置不同的瞄准高度",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            Margin = new Thickness(0, 2, 0, 0)
        });
        configPanel.Children.Add(buttonLocationPanel);
        
        // 扳机阈值设置
        var triggerRow = CreateRow(2);
        AddToRow(triggerRow, 0, CreateCompactSlider("扳机X阈值", nameof(_plugin.SelectedClassTriggerX), 0, 1, 2));
        AddToRow(triggerRow, 1, CreateCompactSlider("扳机Y阈值", nameof(_plugin.SelectedClassTriggerY), 0, 1, 2));
        configPanel.Children.Add(triggerRow);
        
        // 按键绑定设置
        configPanel.Children.Add(CreateLabel("允许瞄准的按键"));
        var buttonRow = CreateRow(3);
        AddToRow(buttonRow, 0, CreateToggleRow("触发按键1", nameof(_plugin.SelectedClassEnableForButton1)));
        AddToRow(buttonRow, 1, CreateToggleRow("触发按键2", nameof(_plugin.SelectedClassEnableForButton2)));
        AddToRow(buttonRow, 2, CreateToggleRow("扳机按键", nameof(_plugin.SelectedClassEnableForTrigger)));
        configPanel.Children.Add(buttonRow);
        
        configPanel.Children.Add(new TextBlock
        {
            Text = "优先级越高越优先瞄准\nY轴偏移: 0=底部 0.5=中心 1=顶部\n扳机阈值: 准星与目标的距离比例，越小越精准\n按键绑定: 只有勾选的按键才会瞄准此类别",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            Margin = new Thickness(0, 6, 0, 0),
            TextWrapping = TextWrapping.Wrap
        });
        
        selectStack.Children.Add(configPanel);
        
        _classPanel.Children.Add(selectCard);
    }
    #endregion

    #region 其它页面
    private void BuildOtherPanel()
    {
        if (_otherPanel == null) return;
        
        // 配置管理
        var configCard = CreateCard("配置管理");
        var configStack = GetCardContent(configCard);
        
        var configRow = CreateRow(2);
        AddToRow(configRow, 0, CreateLabeledComboBox("当前配置", _plugin.ConfigFiles, nameof(_plugin.CurrentConfigName)));
        AddToRow(configRow, 1, CreateLabeledComboBox("默认加载", _plugin.ConfigFiles, nameof(_plugin.DefaultLoadConfigName)));
        configStack.Children.Add(configRow);
        
        var configBtnPanel = new WrapPanel { Margin = new Thickness(0, 8, 0, 0) };
        configBtnPanel.Children.Add(CreateSmallButton("保存", () => _plugin.SaveConfig()));
        configBtnPanel.Children.Add(CreateSmallButton("加载", () => _plugin.LoadConfig()));
        configBtnPanel.Children.Add(CreateSmallButton("刷新", () => _plugin.RefreshConfigFiles()));
        configStack.Children.Add(configBtnPanel);
        
        // 创建新配置
        configStack.Children.Add(CreateLabel("创建新配置"));
        var createRow = new Grid { Margin = new Thickness(0, 0, 0, 4) };
        createRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        createRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        
        var newConfigNameBox = new TextBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(6, 4, 6, 4),
            FontSize = 11
        };
        Grid.SetColumn(newConfigNameBox, 0);
        createRow.Children.Add(newConfigNameBox);
        
        var createBtn = CreateSmallButton("创建", () => 
        {
            _plugin.CreateConfig(newConfigNameBox.Text);
            newConfigNameBox.Text = "";
        });
        createBtn.Margin = new Thickness(6, 0, 0, 0);
        Grid.SetColumn(createBtn, 1);
        createRow.Children.Add(createBtn);
        configStack.Children.Add(createRow);
        
        configStack.Children.Add(new TextBlock
        {
            Text = "默认加载: 启动时自动加载的配置文件\n创建: 以当前参数创建新配置",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            Margin = new Thickness(0, 4, 0, 0)
        });
        _otherPanel.Children.Add(configCard);
        
        // 持续模式
        var continuousCard = CreateCard("持续模式");
        var continuousStack = GetCardContent(continuousCard);
        var continuousRow = CreateRow(2);
        AddToRow(continuousRow, 0, CreateToggleRow("持续自瞄", nameof(_plugin.ContinuousAim)));
        AddToRow(continuousRow, 1, CreateToggleRow("持续扳机", nameof(_plugin.ContinuousTrigger)));
        continuousStack.Children.Add(continuousRow);
        continuousStack.Children.Add(new TextBlock
        {
            Text = "持续自瞄: 识别到目标直接自瞄，无需按键\n持续扳机: 识别到目标直接开枪，无需按键（不自瞄）\n两者均使用统一参数，不受按键绑定限制",
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 10,
            Margin = new Thickness(0, 4, 0, 0),
            TextWrapping = TextWrapping.Wrap
        });
        _otherPanel.Children.Add(continuousCard);
        
        // 参数模式
        var paramCard = CreateCard("参数模式");
        var paramStack = GetCardContent(paramCard);
        paramStack.Children.Add(CreateToggleRow("使用统一参数", nameof(_plugin.UseUnifiedParams)));
        paramStack.Children.Add(new TextBlock 
        { 
            Text = "关闭后可为触发按键1/2和扳机按键设置独立参数", 
            Foreground = new SolidColorBrush(TextSecondary), 
            FontSize = 10,
            TextWrapping = TextWrapping.Wrap
        });
        _otherPanel.Children.Add(paramCard);
        
        // 独立参数配置
        var indepCard = CreateCard("独立参数配置");
        indepCard.SetBinding(VisibilityProperty, CreateBindingWithConverter(nameof(_plugin.UseIndependentParams), new BoolToVisConverter()));
        var indepStack = GetCardContent(indepCard);
        
        indepStack.Children.Add(CreateLabel("选择按键"));
        var btnCombo = CreateComboBox(_plugin.ParamButtonNames);
        btnCombo.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(nameof(_plugin.SelectedParamButtonIndex)));
        indepStack.Children.Add(btnCombo);
        
        indepStack.Children.Add(CreateToggleRow("启用PID", nameof(_plugin.ParamPidEnabled)));
        
        // X轴 PID
        indepStack.Children.Add(CreateLabel("X轴 PID"));
        var indepXRow = CreateRow(3);
        AddToRow(indepXRow, 0, CreateCompactSlider("P", nameof(_plugin.ParamP_X), 0, 1, 3));
        AddToRow(indepXRow, 1, CreateCompactSlider("I", nameof(_plugin.ParamI_X), 0, 1, 3));
        AddToRow(indepXRow, 2, CreateCompactSlider("D", nameof(_plugin.ParamD_X), 0, 1, 3));
        indepStack.Children.Add(indepXRow);
        
        // Y轴 PID
        indepStack.Children.Add(CreateLabel("Y轴 PID"));
        var indepYRow = CreateRow(3);
        AddToRow(indepYRow, 0, CreateCompactSlider("P", nameof(_plugin.ParamP_Y), 0, 1, 3));
        AddToRow(indepYRow, 1, CreateCompactSlider("I", nameof(_plugin.ParamI_Y), 0, 1, 3));
        AddToRow(indepYRow, 2, CreateCompactSlider("D", nameof(_plugin.ParamD_Y), 0, 1, 3));
        indepStack.Children.Add(indepYRow);
        
        var indepRow1 = CreateRow(2);
        AddToRow(indepRow1, 0, CreateCompactSlider("自适应", nameof(_plugin.ParamAdaptiveStrength), 0, 1, 2));
        AddToRow(indepRow1, 1, CreateCompactSlider("速度补偿", nameof(_plugin.ParamVelocityGain), 0, 1, 2));
        indepStack.Children.Add(indepRow1);
        
        var indepRow2 = CreateRow(3);
        AddToRow(indepRow2, 0, CreateCompactSlider("最大像素", nameof(_plugin.ParamMaxPixels), 1, 100, 0));
        AddToRow(indepRow2, 1, CreateCompactSlider("有效范围%", nameof(_plugin.ParamEffectiveRangePercent), 10, 100, 0));
        AddToRow(indepRow2, 2, CreateCompactSlider("粘性%", nameof(_plugin.ParamTargetStickiness), 0, 100, 0));
        indepStack.Children.Add(indepRow2);
        
        var indepRow3 = CreateRow(2);
        AddToRow(indepRow3, 0, CreateCompactSlider("Y偏移", nameof(_plugin.ParamLocation), 0, 1, 2));
        AddToRow(indepRow3, 1, CreateCompactSlider("防抖阈值", nameof(_plugin.ParamDebounceSize), 0, 50, 0));
        indepStack.Children.Add(indepRow3);
        
        var indepToggleRow = CreateRow(2);
        AddToRow(indepToggleRow, 0, CreateToggleRow("亚像素", nameof(_plugin.ParamSubPixelEnabled)));
        AddToRow(indepToggleRow, 1, CreateToggleRow("防抖", nameof(_plugin.ParamDebounceEnabled)));
        indepStack.Children.Add(indepToggleRow);
        
        var indepLockRow1 = CreateRow(2);
        AddToRow(indepLockRow1, 0, CreateToggleRow("锁死", nameof(_plugin.ParamLockOnEnabled)));
        AddToRow(indepLockRow1, 1, CreateCompactSlider("锁死距离", nameof(_plugin.ParamLockOnDistance), 1, 50, 0));
        indepStack.Children.Add(indepLockRow1);
        
        indepStack.Children.Add(CreateCompactSlider("锁死倍率", nameof(_plugin.ParamLockOnMultiplier), 1, 10, 1));
        
        _otherPanel.Children.Add(indepCard);
    }
    #endregion

    #region UI辅助方法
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
            Foreground = new SolidColorBrush(TextPrimary),
            FontSize = 13,
            FontWeight = FontWeights.SemiBold,
            Margin = new Thickness(0, 0, 0, 10)
        });
        stack.Children.Add(new StackPanel { Tag = "content" });
        border.Child = stack;
        return border;
    }
    
    private StackPanel GetCardContent(Border card) => (StackPanel)((StackPanel)card.Child).Children[1];
    
    private TextBlock CreateLabel(string text) => new TextBlock
    {
        Text = text,
        Foreground = new SolidColorBrush(TextSecondary),
        FontSize = 11,
        Margin = new Thickness(0, 4, 0, 2)
    };
    
    private Grid CreateRow(int columns)
    {
        var grid = new Grid { Margin = new Thickness(0, 0, 0, 6) };
        for (int i = 0; i < columns; i++)
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        return grid;
    }
    
    private void AddToRow(Grid row, int col, UIElement element)
    {
        if (col > 0 && element is FrameworkElement fe) fe.Margin = new Thickness(6, 0, 0, 0);
        Grid.SetColumn(element, col);
        row.Children.Add(element);
    }
    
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
    
    private StackPanel CreateLabeledComboBox(string label, System.Collections.IEnumerable items, string bindingPath, bool useIndex = false)
    {
        var stack = new StackPanel();
        stack.Children.Add(CreateLabel(label));
        var combo = CreateComboBox(items);
        if (useIndex)
            combo.SetBinding(ComboBox.SelectedIndexProperty, CreateBinding(bindingPath));
        else
            combo.SetBinding(ComboBox.SelectedItemProperty, CreateBinding(bindingPath));
        stack.Children.Add(combo);
        return stack;
    }
    
    private Button CreateButton(string text, Action onClick)
    {
        var btn = new Button
        {
            Content = text,
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(10, 5, 10, 5),
            FontSize = 11,
            Cursor = System.Windows.Input.Cursors.Hand
        };
        btn.Click += (s, e) => onClick();
        return btn;
    }
    
    private Button CreateSmallButton(string text, Action onClick)
    {
        var btn = new Button
        {
            Content = text,
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(8, 3, 8, 3),
            FontSize = 10,
            Margin = new Thickness(0, 0, 6, 0),
            Cursor = System.Windows.Input.Cursors.Hand
        };
        btn.Click += (s, e) => onClick();
        return btn;
    }
    
    private Button CreatePrimaryButton(string text, Action onClick)
    {
        var btn = new Button
        {
            Content = text,
            Background = new SolidColorBrush(AccentColor),
            Foreground = new SolidColorBrush(Colors.Black),
            BorderThickness = new Thickness(0),
            Padding = new Thickness(14, 6, 14, 6),
            FontSize = 11,
            FontWeight = FontWeights.SemiBold,
            Cursor = System.Windows.Input.Cursors.Hand
        };
        btn.Click += (s, e) => onClick();
        return btn;
    }
    
    /// <summary>
    /// 创建紧凑型滑动条（带可编辑输入框）
    /// </summary>
    private StackPanel CreateCompactSlider(string label, string bindingPath, double min, double max, int decimals)
    {
        var stack = new StackPanel { Margin = new Thickness(0, 0, 0, 2) };
        
        // 标签和输入框行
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
        
        // 可编辑输入框
        var textBox = new TextBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(AccentColor),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            FontSize = 10,
            Width = 50,
            Padding = new Thickness(4, 2, 4, 2),
            TextAlignment = TextAlignment.Center
        };
        var textBinding = CreateBinding(bindingPath);
        textBinding.StringFormat = decimals > 0 ? $"F{decimals}" : "0";
        textBinding.UpdateSourceTrigger = System.Windows.Data.UpdateSourceTrigger.LostFocus;
        textBox.SetBinding(TextBox.TextProperty, textBinding);
        Grid.SetColumn(textBox, 1);
        header.Children.Add(textBox);
        
        stack.Children.Add(header);
        
        // 滑动条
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
    
    private StackPanel CreateCompactTextBox(string label, string bindingPath)
    {
        var stack = new StackPanel();
        stack.Children.Add(CreateLabel(label));
        var textBox = new TextBox
        {
            Background = new SolidColorBrush(ControlBg),
            Foreground = new SolidColorBrush(TextPrimary),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            Padding = new Thickness(6, 4, 6, 4),
            FontSize = 11
        };
        var binding = CreateBinding(bindingPath);
        binding.UpdateSourceTrigger = System.Windows.Data.UpdateSourceTrigger.LostFocus;
        textBox.SetBinding(TextBox.TextProperty, binding);
        stack.Children.Add(textBox);
        return stack;
    }
    
    private StackPanel CreateToggleRow(string label, string bindingPath)
    {
        var row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 2, 0, 4) };
        var toggle = new CheckBox { Foreground = new SolidColorBrush(TextPrimary), VerticalContentAlignment = VerticalAlignment.Center };
        toggle.SetBinding(CheckBox.IsCheckedProperty, CreateBinding(bindingPath));
        row.Children.Add(toggle);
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
        var indicator = new Ellipse { Width = 8, Height = 8, Margin = new Thickness(0, 0, 5, 0) };
        indicator.SetBinding(Ellipse.FillProperty, CreateBindingWithConverter(bindingPath, new BoolToColorConverter()));
        stack.Children.Add(indicator);
        stack.Children.Add(new TextBlock { Text = label, Foreground = new SolidColorBrush(TextSecondary), FontSize = 10 });
        border.Child = stack;
        return border;
    }
    
    private System.Windows.Data.Binding CreateBinding(string path) => new System.Windows.Data.Binding(path)
    {
        Source = _plugin,
        Mode = System.Windows.Data.BindingMode.TwoWay,
        UpdateSourceTrigger = System.Windows.Data.UpdateSourceTrigger.PropertyChanged
    };
    
    private System.Windows.Data.Binding CreateBindingWithConverter(string path, System.Windows.Data.IValueConverter converter) => new System.Windows.Data.Binding(path)
    {
        Source = _plugin,
        Mode = System.Windows.Data.BindingMode.OneWay,
        Converter = converter
    };
    #endregion

    #region 说明页面
    private void BuildHelpPanel()
    {
        if (_helpPanel == null) return;
        
        // 快速入门
        var quickCard = CreateCard("🚀 快速入门");
        var quickStack = GetCardContent(quickCard);
        quickStack.Children.Add(CreateHelpText(@"【基本使用流程】
1. 移动页 → 选择设备类型 → 连接设备
2. 自瞄页 → 设置触发按键（如右键）
3. 点击顶部「自瞄」开关 或 按 DEL 键
4. 按住触发按键，准星自动移向目标

【设备类型说明】
• SendInput：软件模拟，无需硬件，部分游戏可能检测或者无效
• MAKCU：串口硬件设备，需要COM端口
• Net：网络硬件设备，需要IP/端口/UUID
• DhzBox：DHZ盒子，需要IP/端口/随机码"));
        _helpPanel.Children.Add(quickCard);
        
        // 核心流程说明
        var flowCard = CreateCard("⚙️ 自瞄工作流程");
        var flowStack = GetCardContent(flowCard);
        flowStack.Children.Add(CreateHelpText(@"每一帧的处理流程：

1️⃣ 按键检测
   检查触发按键1/2、扳机按键是否按下

2️⃣ 类别过滤
   根据按键绑定过滤可瞄准的类别
   （持续模式跳过此步骤）

3️⃣ 目标选择
   优先级高的类别优先 → 距离近的目标优先
   目标粘性防止多目标时频繁切换

4️⃣ Y轴偏移计算
   根据类别配置和按键独立设置确定瞄准高度

5️⃣ PID控制
   计算移动量，平滑追踪目标

6️⃣ 移动限制
   最大像素限制、防抖过滤、锁死加速

7️⃣ 执行移动
   通过设备移动鼠标"));
        _helpPanel.Children.Add(flowCard);
        
        // PID参数说明
        var pidCard = CreateCard("🎯 PID参数详解");
        var pidStack = GetCardContent(pidCard);
        pidStack.Children.Add(CreateHelpText(@"PID 控制准星移动的速度和平滑度：

【P (比例)】响应速度
  值越大 → 移动越快，但可能抖动/过冲
  值越小 → 移动越慢，更平滑
  推荐: 0.2~0.5

【I (积分)】消除残差
  帮助准星最终精确对准目标
  值过大会导致过冲和震荡
  推荐: 0.05~0.15

【D (微分)】抑制震荡
  减少快速移动时的抖动
  值过大会让移动变慢
  推荐: 0.05~0.2

【自适应强度】
  误差大时自动加速，误差小时自动减速
  0=关闭，1=最强
  推荐: 0.3~0.6

【速度补偿】
  预测目标移动方向，提前补偿
  适合追踪移动目标
  推荐: 0.2~0.5

【调参口诀】
• 太慢？加 P
• 抖动？减 P 或 加 D
• 对不准？加 I（但别太大）
• 追不上移动目标？加速度补偿"));
        _helpPanel.Children.Add(pidCard);
        
        // 限制参数说明
        var limitCard = CreateCard("📏 限制参数详解");
        var limitStack = GetCardContent(limitCard);
        limitStack.Children.Add(CreateHelpText(@"【最大像素】
  单次移动的最大距离（像素）
  值越小越平滑，但追踪速度受限
  推荐: 10~30

【有效范围%】
  只瞄准画面中心多大范围内的目标
  50% = 只瞄准画面中心一半区域的目标
  推荐: 30~60

【目标粘性%】
  防止多目标时频繁切换
  30% = 新目标需要比当前目标近30%才切换
  推荐: 20~40

【防抖阈值】
  准星与目标距离小于此值时不移动
  防止对准后的微小抖动
  推荐: 2~5

【亚像素】
  累积小数移动量，更精确
  建议开启"));
        _helpPanel.Children.Add(limitCard);
        
        // 锁死功能说明
        var lockCard = CreateCard("🔒 锁死功能详解");
        var lockStack = GetCardContent(lockCard);
        lockStack.Children.Add(CreateHelpText(@"锁死功能：准星接近目标时加速锁定

【工作原理】
当准星与目标距离 < 锁死距离时：
  移动速度 × 锁死倍率
  距离越近，倍率越高（平滑过渡）

【参数设置】
• 锁死距离: 触发锁死的像素距离
  推荐: 5~15
• 锁死倍率: 最大加速倍数
  推荐: 2~5

【使用场景】
• 解决「准星总是滑过目标」的问题
• 提高近距离锁定的精确度"));
        _helpPanel.Children.Add(lockCard);
        
        // Y轴偏移图解
        var locationCard = CreateCard("📍 Y轴偏移详解");
        var locationStack = GetCardContent(locationCard);
        locationStack.Children.Add(CreateLocationDiagram());
        locationStack.Children.Add(CreateHelpText(@"Y轴偏移决定瞄准目标框的哪个位置：

【数值含义】
• 0.0 = 瞄准底部（脚部）
• 0.5 = 瞄准中心（胸口）
• 0.75 = 瞄准偏上（颈部/头部）
• 1.0 = 瞄准顶部（头顶）

【设置层级】
1. 类别默认值：每个类别的基础偏移
2. 按键独立值：开启后可为每个按键单独设置

【典型配置】
• 爆头流：0.8~0.95
• 稳健流：0.5~0.7
• 单类别多按键：按键1=0.9(头) 按键2=0.5(身)"));
        _helpPanel.Children.Add(locationCard);
        
        // 扳机阈值图解
        var triggerCard = CreateCard("🔫 扳机功能详解");
        var triggerStack = GetCardContent(triggerCard);
        triggerStack.Children.Add(CreateTriggerDiagram());
        triggerStack.Children.Add(CreateHelpText(@"扳机功能：准星对准目标时自动开枪

【阈值说明】
阈值决定「对准」的判定范围：
• 1.0 = 整个目标框都算对准
• 0.5 = 目标框中心50%区域
• 0.2 = 只有非常接近中心才算

【参数设置】
• 触发间隔: 两次开枪的最小间隔(ms)
• 首次延迟: 进入阈值区域后等待多久开枪
  用于防止误触发

【每个类别可单独设置阈值】
在「类别」页面为不同类别设置不同精度要求"));
        _helpPanel.Children.Add(triggerCard);
        
        // 类别配置说明
        var classCard = CreateCard("📦 类别配置详解");
        var classStack = GetCardContent(classCard);
        classStack.Children.Add(CreateHelpText(@"每个检测类别可独立配置：

【基础设置】
• 启用：是否瞄准此类别
• 优先级：数值越大越优先（0~10）
• 默认Y轴偏移：此类别的瞄准高度

【按键独立Y轴】
开启后，同一类别可为不同按键设置不同高度：
  例：人物类别
  • 触发按键1 → Y轴=0.9（瞄头）
  • 触发按键2 → Y轴=0.5（瞄身）
  • 扳机按键 → Y轴=0.9（打头）

【按键绑定】
控制哪些按键可以瞄准此类别：
  例：头部类别只勾选「触发按键1」
      身体类别只勾选「触发按键2」
  → 实现右键瞄头、侧键瞄身

【扳机阈值】
此类别的开枪精度要求（X/Y方向）"));
        _helpPanel.Children.Add(classCard);
        
        // 持续模式说明
        var continuousCard = CreateCard("♾️ 持续模式详解");
        var continuousStack = GetCardContent(continuousCard);
        continuousStack.Children.Add(CreateHelpText(@"无需按键，自动执行的模式：

【持续自瞄】
• 识别到目标就自动瞄准
• 无需按任何按键
• 使用统一参数
• 不受类别按键绑定限制

【持续扳机】
• 准星对准目标（达到阈值）就自动开枪
• 无需按任何按键
• 只开枪，不自动瞄准
• 不受类别按键绑定限制

【组合使用】
• 只开持续自瞄：自动追踪，手动开枪
• 只开持续扳机：手动瞄准，自动开枪
• 两个都开：全自动（慎用）

⚠️ 持续模式会瞄准所有启用的类别"));
        _helpPanel.Children.Add(continuousCard);
        
        // 压枪功能说明
        var recoilCard = CreateCard("⬇️ 压枪功能详解");
        var recoilStack = GetCardContent(recoilCard);
        recoilStack.Children.Add(CreateHelpText(@"自动下拉鼠标抵消后坐力：

【压枪模式】
• 持续下拉：按住按键持续向下移动
• 两段式：首发大幅下拉，之后持续下拉
• Lua脚本：自定义压枪曲线

【参数说明】
• 压枪速度：每帧下拉的像素数
• 启动延迟：按下按键后多久开始压枪
• 首发下拉：两段式模式的首发下拉量
• 首发时长：首发下拉持续多久

【触发模式】
• 自由压枪：只要按住按键就压枪
• 仅自瞄时：只有自瞄激活时才压枪

【Lua脚本】
可编写自定义脚本实现复杂压枪曲线
脚本放在 scripts 文件夹"));
        _helpPanel.Children.Add(recoilCard);
        
        // Y轴解锁说明
        var unlockCard = CreateCard("🔓 Y轴解锁详解");
        var unlockStack = GetCardContent(unlockCard);
        unlockStack.Children.Add(CreateHelpText(@"开枪时解锁Y轴，配合压枪使用：

【工作原理】
正常自瞄时会锁定Y轴（保持瞄准高度）
开启Y轴解锁后：
  按住左键超过设定时间 → 解锁Y轴
  解锁后自瞄不再控制Y轴，让压枪生效

【使用场景】
• 自瞄+压枪组合使用
• 先瞄准目标，开枪后让压枪接管Y轴

【参数设置】
• 解锁延迟：按住左键多久后解锁(ms)
  推荐: 50~200"));
        _helpPanel.Children.Add(unlockCard);
        
        // 背闪功能说明
        var flashCard = CreateCard("⚡ 背闪功能详解");
        var flashStack = GetCardContent(flashCard);
        flashStack.Children.Add(CreateHelpText(@"检测到特定类别时自动转向躲避：

【工作原理】
检测到指定类别（如闪光弹）时：
  自动向背离目标的方向快速移动
  可选自动回移到原位置

【参数设置】
• 触发类别：触发背闪的检测类别
• 背闪方向：自动/固定左/固定右
• 背闪距离：移动的像素距离
• 回移延迟：背闪后多久回移
• 冷却时间：两次背闪的最小间隔

【使用场景】
• 自动躲避闪光弹
• 检测到特定目标时快速转向"));
        _helpPanel.Children.Add(flashCard);
        
        // 独立参数说明
        var indepCard = CreateCard("🎛️ 独立参数模式");
        var indepStack = GetCardContent(indepCard);
        indepStack.Children.Add(CreateHelpText(@"为不同按键设置不同的自瞄参数：

【开启方式】
在「其它」页面关闭「使用统一参数」

【可独立设置的参数】
• PID参数（P/I/D/自适应/速度补偿）
• 限制参数（最大像素/有效范围/粘性）
• 锁死参数
• 防抖参数
• Y轴偏移

【按键分类】
• 触发按键1：自瞄页设置的第一个按键
• 触发按键2：自瞄页设置的第二个按键
• 扳机按键：高级页设置的扳机按键

【使用场景】
• 右键精确瞄准（低P值）
• 侧键快速甩枪（高P值）"));
        _helpPanel.Children.Add(indepCard);
        
        // 常见问题
        var faqCard = CreateCard("❓ 常见问题");
        var faqStack = GetCardContent(faqCard);
        faqStack.Children.Add(CreateHelpText(@"Q: 准星抖动/震荡怎么办？
A: 降低P值，或增加D值

Q: 追踪太慢跟不上目标？
A: 增加P值，增加最大像素，增加速度补偿

Q: 准星总是滑过目标？
A: 开启锁死功能，或降低P值

Q: 多目标时频繁切换？
A: 增加目标粘性，或设置类别优先级

Q: 想要不同按键瞄不同部位？
A: 方法1：类别页开启「按键独立Y轴」
   方法2：创建多个类别，用按键绑定区分

Q: 扳机不开枪？
A: 检查扳机阈值是否太小，检查类别是否启用

Q: 配置如何保存？
A: 在「其它」页面保存配置，可设置默认加载"));
        _helpPanel.Children.Add(faqCard);
    }
    
    private TextBlock CreateHelpText(string text)
    {
        return new TextBlock
        {
            Text = text,
            Foreground = new SolidColorBrush(TextSecondary),
            FontSize = 11,
            TextWrapping = TextWrapping.Wrap,
            LineHeight = 18
        };
    }
    
    /// <summary>
    /// 创建Y轴偏移图解
    /// </summary>
    private Border CreateLocationDiagram()
    {
        var border = new Border
        {
            Background = new SolidColorBrush(ControlBg),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(4),
            Padding = new Thickness(16, 12, 16, 12),
            Margin = new Thickness(0, 0, 0, 8),
            HorizontalAlignment = HorizontalAlignment.Center
        };
        
        var canvas = new Canvas { Width = 200, Height = 120 };
        
        // 目标框
        var targetBox = new Border
        {
            Width = 60,
            Height = 100,
            BorderBrush = new SolidColorBrush(AccentColor),
            BorderThickness = new Thickness(2),
            Background = new SolidColorBrush(Color.FromArgb(30, 0, 212, 170))
        };
        Canvas.SetLeft(targetBox, 70);
        Canvas.SetTop(targetBox, 10);
        canvas.Children.Add(targetBox);
        
        // 标注线和文字 - 1.0是顶部，0是底部
        var positions = new[] { (1.0, "1.0 顶部"), (0.75, "0.75 爆头"), (0.5, "0.5 中心"), (0.0, "0.0 底部") };
        foreach (var (ratio, label) in positions)
        {
            // 1.0在顶部(y=10)，0在底部(y=110)
            double y = 10 + 100 * (1.0 - ratio);
            
            // 横线
            var line = new System.Windows.Shapes.Line
            {
                X1 = 135, X2 = 155,
                Y1 = y, Y2 = y,
                Stroke = new SolidColorBrush(TextSecondary),
                StrokeThickness = 1
            };
            canvas.Children.Add(line);
            
            // 标注点
            var dot = new Ellipse
            {
                Width = 6, Height = 6,
                Fill = ratio == 0.75 ? new SolidColorBrush(AccentColor) : new SolidColorBrush(TextSecondary)
            };
            Canvas.SetLeft(dot, 97);
            Canvas.SetTop(dot, y - 3);
            canvas.Children.Add(dot);
            
            // 文字
            var text = new TextBlock
            {
                Text = label,
                Foreground = new SolidColorBrush(ratio == 0.75 ? AccentColor : TextSecondary),
                FontSize = 9
            };
            Canvas.SetLeft(text, 158);
            Canvas.SetTop(text, y - 6);
            canvas.Children.Add(text);
        }
        
        // 左侧标题
        var title = new TextBlock
        {
            Text = "目标框",
            Foreground = new SolidColorBrush(TextPrimary),
            FontSize = 10
        };
        Canvas.SetLeft(title, 10);
        Canvas.SetTop(title, 50);
        canvas.Children.Add(title);
        
        border.Child = canvas;
        return border;
    }
    
    /// <summary>
    /// 创建扳机阈值图解
    /// </summary>
    private Border CreateTriggerDiagram()
    {
        var border = new Border
        {
            Background = new SolidColorBrush(ControlBg),
            BorderBrush = new SolidColorBrush(BorderColorVal),
            BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(4),
            Padding = new Thickness(16, 12, 16, 12),
            Margin = new Thickness(0, 0, 0, 8),
            HorizontalAlignment = HorizontalAlignment.Center
        };
        
        var canvas = new Canvas { Width = 280, Height = 100 };
        
        // 三个示例框
        var examples = new[] { (1.0, "阈值=1.0"), (0.5, "阈值=0.5"), (0.2, "阈值=0.2") };
        for (int i = 0; i < examples.Length; i++)
        {
            double x = 20 + i * 90;
            var (threshold, label) = examples[i];
            
            // 外框（目标框）
            var outerBox = new Border
            {
                Width = 60,
                Height = 60,
                BorderBrush = new SolidColorBrush(TextSecondary),
                BorderThickness = new Thickness(1)
            };
            Canvas.SetLeft(outerBox, x);
            Canvas.SetTop(outerBox, 10);
            canvas.Children.Add(outerBox);
            
            // 内框（触发区域）
            double innerSize = 60 * threshold;
            var innerBox = new Border
            {
                Width = innerSize,
                Height = innerSize,
                Background = new SolidColorBrush(Color.FromArgb(80, 0, 212, 170)),
                BorderBrush = new SolidColorBrush(AccentColor),
                BorderThickness = new Thickness(1)
            };
            Canvas.SetLeft(innerBox, x + (60 - innerSize) / 2);
            Canvas.SetTop(innerBox, 10 + (60 - innerSize) / 2);
            canvas.Children.Add(innerBox);
            
            // 中心准星
            var crosshair = new Ellipse
            {
                Width = 4, Height = 4,
                Fill = new SolidColorBrush(Colors.Red)
            };
            Canvas.SetLeft(crosshair, x + 28);
            Canvas.SetTop(crosshair, 38);
            canvas.Children.Add(crosshair);
            
            // 标签
            var text = new TextBlock
            {
                Text = label,
                Foreground = new SolidColorBrush(TextSecondary),
                FontSize = 9
            };
            Canvas.SetLeft(text, x + 8);
            Canvas.SetTop(text, 75);
            canvas.Children.Add(text);
        }
        
        border.Child = canvas;
        return border;
    }
    #endregion

    #region 事件处理
    private void Plugin_PropertyChanged(object? sender, System.ComponentModel.PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(_plugin.IsConnected) || e.PropertyName == nameof(_plugin.ConnectionStatus))
            Dispatcher.Invoke(UpdateConnectionStatus);
    }
    
    private void UpdateConnectionStatus()
    {
        if (_statusIndicator == null || _statusText == null) return;
        if (_plugin.IsConnected)
        {
            _statusIndicator.Fill = new SolidColorBrush(AccentColor);
            _statusText.Text = _plugin.ConnectionStatus;
        }
        else
        {
            _statusIndicator.Fill = new SolidColorBrush(Color.FromRgb(0xFF, 0x66, 0x66));
            _statusText.Text = "未连接";
        }
    }
    
    protected override void OnClosed(EventArgs e)
    {
        _plugin.PropertyChanged -= Plugin_PropertyChanged;
        base.OnClosed(e);
    }
    #endregion
}
