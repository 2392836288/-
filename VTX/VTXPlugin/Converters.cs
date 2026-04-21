using System.Globalization;
using System.Windows.Data;
using System.Windows.Media;

namespace VTXPlugin;

/// <summary>Bool → 颜色（绿/灰）</summary>
public class BoolToColorConverter : IValueConverter
{
    public object Convert(object value, Type t, object p, CultureInfo c)
        => new SolidColorBrush(value is true ? Color.FromRgb(0x00, 0xD4, 0xAA) : Color.FromRgb(0x6B, 0x72, 0x80));
    public object ConvertBack(object v, Type t, object p, CultureInfo c) => throw new NotImplementedException();
}

/// <summary>Bool → 文字</summary>
public class BoolToTextConverter : IValueConverter
{
    public string TrueText { get; set; } = "是";
    public string FalseText { get; set; } = "否";

    public BoolToTextConverter() { }
    public BoolToTextConverter(string trueText, string falseText) { TrueText = trueText; FalseText = falseText; }

    public object Convert(object value, Type t, object p, CultureInfo c)
        => value is true ? TrueText : FalseText;
    public object ConvertBack(object v, Type t, object p, CultureInfo c) => throw new NotImplementedException();
}

/// <summary>枚举 → bool（用于 RadioButton 绑定）</summary>
public class EnumToBoolConverter : IValueConverter
{
    public object Convert(object value, Type t, object p, CultureInfo c)
        => value?.Equals(p) ?? false;
    public object ConvertBack(object value, Type t, object p, CultureInfo c)
        => value is true ? p : Binding.DoNothing;
}
