using System.Windows;
using System.Windows.Media;

namespace DeviceControlPlugin;

/// <summary>
/// WPF 值转换器
/// </summary>
public class BoolToVisConverter : System.Windows.Data.IValueConverter
{
    private readonly bool _invert;
    
    public BoolToVisConverter(bool invert = false) => _invert = invert;
    
    public object Convert(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture)
    {
        bool b = value is bool bVal && bVal;
        if (_invert) b = !b;
        return b ? Visibility.Visible : Visibility.Collapsed;
    }
    
    public object ConvertBack(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture) 
        => throw new NotImplementedException();
}

public class BoolToColorConverter : System.Windows.Data.IValueConverter
{
    private static readonly SolidColorBrush OffBrush = new(Color.FromRgb(0xFF, 0x66, 0x66)); // 红色
    private static readonly SolidColorBrush OnBrush = new(Color.FromRgb(0x00, 0xD4, 0xAA));  // 绿色
    
    public object Convert(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture) 
        => value is bool b && b ? OnBrush : OffBrush;
    
    public object ConvertBack(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture) 
        => throw new NotImplementedException();
}

/// <summary>
/// 当集合数量为0时显示，否则隐藏
/// </summary>
public class CountToVisibilityConverter : System.Windows.Data.IValueConverter
{
    public object Convert(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture)
    {
        int count = value is int c ? c : 0;
        return count == 0 ? Visibility.Visible : Visibility.Collapsed;
    }
    
    public object ConvertBack(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture) 
        => throw new NotImplementedException();
}

/// <summary>
/// 当集合数量大于0时显示，否则隐藏（与 CountToVisibilityConverter 相反）
/// </summary>
public class CountToVisibilityConverterInverse : System.Windows.Data.IValueConverter
{
    public object Convert(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture)
    {
        int count = value is int c ? c : 0;
        return count > 0 ? Visibility.Visible : Visibility.Collapsed;
    }
    
    public object ConvertBack(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture) 
        => throw new NotImplementedException();
}
