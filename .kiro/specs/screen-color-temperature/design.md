# Design Document

## Overview

本设计扩展 ScreenLight 应用程序，增加屏幕色温调节功能。通过 Windows GDI Gamma Ramp API 实现软件级别的色温控制，允许用户调整显示器从暖色调（3000K）到冷色调（6500K）的色彩温度。

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    ScreenLight Application                   │
├─────────────────────────────────────────────────────────────┤
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────────────┐  │
│  │   UI Layer  │  │  Monitor    │  │   Color Temp        │  │
│  │  (Win32)    │◄─┤  Manager    │◄─┤   Controller        │  │
│  │             │  │             │  │   (Gamma Ramp)      │  │
│  └─────────────┘  └─────────────┘  └─────────────────────┘  │
│                          │                    │              │
│                          ▼                    ▼              │
│                   ┌─────────────┐  ┌─────────────────────┐  │
│                   │  DDC/CI     │  │   GDI Gamma API     │  │
│                   │  Interface  │  │   (SetDeviceGammaRamp)│ │
│                   └─────────────┘  └─────────────────────┘  │
└─────────────────────────────────────────────────────────────┘
```

## Components and Interfaces

### 1. Color Temperature Controller

负责色温计算和 Gamma Ramp 管理。

```cpp
// 色温范围常量
#define COLOR_TEMP_MIN      3000    // 最暖色温 (K)
#define COLOR_TEMP_MAX      6500    // 最冷色温 (K)
#define COLOR_TEMP_DEFAULT  6500    // 默认色温 (K)

// 色温相关函数
void InitColorTemperature();                          // 初始化，保存原始 Gamma
void CleanupColorTemperature();                       // 清理，恢复原始 Gamma
BOOL SetColorTemperature(HDC hdc, int kelvin);        // 设置色温
void CalculateColorTempRGB(int kelvin, double* r, double* g, double* b);  // 计算 RGB 系数
int SliderPosToKelvin(int pos);                       // 滑块位置转色温值
int KelvinToSliderPos(int kelvin);                    // 色温值转滑块位置
```

### 2. Extended MonitorInfo Structure

扩展现有的显示器信息结构以支持色温。

```cpp
struct MonitorInfo {
    // 现有字段...
    HANDLE hPhysicalMonitor;
    WCHAR szDescription[128];
    DWORD dwMinBrightness;
    DWORD dwMaxBrightness;
    DWORD dwCurrentBrightness;
    BOOL bSupportsBrightness;
    BOOL bIsWMI;
    
    // 新增色温相关字段
    int nColorTemperature;              // 当前色温值 (K)
    WORD wOriginalGammaRamp[3][256];    // 原始 Gamma Ramp (R, G, B)
    HDC hMonitorDC;                     // 显示器 DC 句柄
};
```

### 3. UI Controls

新增的 UI 控件定义。

```cpp
// 新控件 ID (添加到 Resource.h)
#define IDC_COLORTEMP_SLIDER    1006    // 色温滑动条
#define IDC_COLORTEMP_LABEL     1007    // 色温标签
#define IDC_COLORTEMP_TITLE     1008    // "色温:" 标签

// 全局控件句柄
HWND g_hColorTempSlider = NULL;
HWND g_hColorTempLabel = NULL;
HWND g_hColorTempTitle = NULL;
```

## Data Models

### Color Temperature to RGB Conversion

使用 Tanner Helland 的色温转 RGB 算法（基于 CIE 色彩空间近似）：

| 色温范围 | R 计算 | G 计算 | B 计算 |
|---------|--------|--------|--------|
| < 6600K | 255 | 99.4708 * ln(temp/100) - 161.1196 | 138.5177 * ln(temp/100 - 10) - 305.0448 |
| ≥ 6600K | 329.698 * (temp/100 - 60)^-0.1332 | 288.1221 * (temp/100 - 60)^-0.0755 | 255 |

### Gamma Ramp Structure

Windows Gamma Ramp 是一个 256 项的查找表，每个颜色通道一个：

```cpp
// Windows API 结构
typedef struct _RAMP {
    WORD Red[256];
    WORD Green[256];
    WORD Blue[256];
} RAMP;
```

### Slider to Kelvin Mapping

滑块位置 (0-100) 到色温值 (3000K-6500K) 的线性映射：

```
kelvin = COLOR_TEMP_MIN + (sliderPos * (COLOR_TEMP_MAX - COLOR_TEMP_MIN) / 100)
sliderPos = (kelvin - COLOR_TEMP_MIN) * 100 / (COLOR_TEMP_MAX - COLOR_TEMP_MIN)
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: Color temperature label format

*For any* color temperature value in the range 3000-6500, the label SHALL display the string "{value}K".

**Validates: Requirements 1.5, 3.2**

### Property 2: Slider position to Kelvin round-trip

*For any* slider position in range 0-100, converting to Kelvin and back to slider position SHALL return the original value (within rounding tolerance of ±1).

**Validates: Requirements 1.2**

### Property 3: RGB coefficient bounds

*For any* color temperature value in range 3000-6500K, the calculated RGB coefficients SHALL each be in the range [0.0, 1.0].

**Validates: Requirements 5.2**

### Property 4: Monitor-specific color temperature isolation

*For any* color temperature change on a selected monitor, the Gamma Ramp of other monitors SHALL remain unchanged.

**Validates: Requirements 2.2**

### Property 5: Original Gamma Ramp restoration

*For any* monitor that had its color temperature modified, calling CleanupColorTemperature SHALL restore the Gamma Ramp to its original saved values.

**Validates: Requirements 4.1, 5.1**

### Property 6: Color temperature state preservation on API failure

*For any* failed SetDeviceGammaRamp call, the monitor's stored color temperature value SHALL remain at its previous value.

**Validates: Requirements 5.3**

### Property 7: Slider synchronization on monitor selection

*For any* monitor selection change, the color temperature slider position SHALL equal the selected monitor's stored color temperature converted to slider position.

**Validates: Requirements 2.1**

## Algorithm Details

### Color Temperature to RGB Calculation

```cpp
void CalculateColorTempRGB(int kelvin, double* r, double* g, double* b)
{
    // 限制范围
    if (kelvin < 1000) kelvin = 1000;
    if (kelvin > 40000) kelvin = 40000;
    
    double temp = kelvin / 100.0;
    
    // 计算红色
    if (temp <= 66) {
        *r = 1.0;
    } else {
        *r = 329.698727446 * pow(temp - 60, -0.1332047592) / 255.0;
        if (*r < 0) *r = 0;
        if (*r > 1) *r = 1;
    }
    
    // 计算绿色
    if (temp <= 66) {
        *g = (99.4708025861 * log(temp) - 161.1195681661) / 255.0;
    } else {
        *g = 288.1221695283 * pow(temp - 60, -0.0755148492) / 255.0;
    }
    if (*g < 0) *g = 0;
    if (*g > 1) *g = 1;
    
    // 计算蓝色
    if (temp >= 66) {
        *b = 1.0;
    } else if (temp <= 19) {
        *b = 0;
    } else {
        *b = (138.5177312231 * log(temp - 10) - 305.0447927307) / 255.0;
        if (*b < 0) *b = 0;
        if (*b > 1) *b = 1;
    }
}
```

### Gamma Ramp Application

```cpp
BOOL SetColorTemperature(HDC hdc, int kelvin)
{
    double r, g, b;
    CalculateColorTempRGB(kelvin, &r, &g, &b);
    
    WORD ramp[3][256];
    for (int i = 0; i < 256; i++) {
        ramp[0][i] = (WORD)(i * 256 * r);  // Red
        ramp[1][i] = (WORD)(i * 256 * g);  // Green
        ramp[2][i] = (WORD)(i * 256 * b);  // Blue
    }
    
    return SetDeviceGammaRamp(hdc, ramp);
}
```

## UI Layout

窗口高度从 180px 增加到约 220px 以容纳新控件：

```
┌─────────────────────────────────────────────┐
│  显示器: [下拉框选择显示器          ▼]      │  Y=20
│                                             │
│  亮度:   [========●================] 50%    │  Y=55
│                                             │
│  色温:   [========●================] 5000K  │  Y=95
│                                             │
│  ☑ 开机启动                                 │  Y=135
└─────────────────────────────────────────────┘
```

## Error Handling

| 场景 | 处理方式 |
|------|----------|
| GetDeviceGammaRamp 失败 | 使用默认 Gamma Ramp，记录警告 |
| SetDeviceGammaRamp 失败 | 保持当前状态，不更新存储的色温值 |
| 无法获取显示器 DC | 禁用该显示器的色温控制 |
| 系统休眠恢复 | 重新获取 DC 并应用当前色温设置 |

## Testing Strategy

### Unit Tests

- 测试 `CalculateColorTempRGB` 函数的边界值（3000K, 6500K）
- 测试 `SliderPosToKelvin` 和 `KelvinToSliderPos` 的转换正确性
- 测试标签格式化函数

### Property-Based Tests

使用 C++ 属性测试框架验证：

1. **Property 1**: 生成随机色温值，验证标签格式为 "{value}K"
2. **Property 2**: 生成随机滑块位置，验证 Kelvin 转换的往返一致性
3. **Property 3**: 生成随机色温值，验证 RGB 系数在 [0, 1] 范围内
4. **Property 4**: 模拟多显示器场景，验证色温变更的隔离性
5. **Property 5**: 验证 Gamma Ramp 恢复的完整性
6. **Property 6**: 模拟 API 失败，验证状态保持
7. **Property 7**: 模拟显示器切换，验证滑块同步

### Integration Tests

- 完整的色温调节流程测试
- 与亮度调节的交互测试
- 系统休眠恢复后的色温恢复测试
