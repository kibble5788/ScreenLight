# Design Document

## Overview

ScreenLight 是一个基于 Win32 API 的 Windows 桌面应用程序，使用 DDC/CI 协议控制扩展显示器的亮度。程序采用单窗口设计，通过 Windows 高级监视器配置 API 与显示器硬件通信。

## Architecture

```
┌─────────────────────────────────────────────────────────┐
│                    ScreenLight Application               │
├─────────────────────────────────────────────────────────┤
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────────┐  │
│  │   UI Layer  │  │  Monitor    │  │   DDC/CI        │  │
│  │  (Win32)    │◄─┤  Manager    │◄─┤   Interface     │  │
│  │             │  │             │  │   (Dxva2.lib)   │  │
│  └─────────────┘  └─────────────┘  └─────────────────┘  │
└─────────────────────────────────────────────────────────┘
                           │
                           ▼
              ┌─────────────────────────┐
              │   Physical Monitors     │
              │   (via DDC/CI)          │
              └─────────────────────────┘
```

## Components and Interfaces

### 1. Monitor Manager

负责显示器的枚举、检测和管理。

```cpp
// 显示器信息结构
struct MonitorInfo {
    HANDLE hPhysicalMonitor;      // 物理显示器句柄
    WCHAR szDescription[128];     // 显示器描述
    DWORD dwMinBrightness;        // 最小亮度值
    DWORD dwMaxBrightness;        // 最大亮度值
    DWORD dwCurrentBrightness;    // 当前亮度值
    BOOL bSupportsBrightness;     // 是否支持亮度控制
};

// 核心函数
BOOL InitMonitors();              // 初始化并枚举显示器
void CleanupMonitors();           // 清理显示器资源
```

### 2. UI Layer

基于 Win32 API 的用户界面组件。

```cpp
// 控件 ID
#define IDC_BRIGHTNESS_SLIDER  1001  // 亮度滑动条
#define IDC_BRIGHTNESS_LABEL   1002  // 百分比标签
#define IDC_MONITOR_COMBO      1003  // 显示器选择下拉框

// UI 函数
void CreateControls(HWND hWnd);           // 创建控件
void UpdateBrightnessLabel(HWND, int);    // 更新亮度标签
```

### 3. DDC/CI Interface

通过 Windows API 与显示器通信。

| API | 用途 |
|-----|------|
| `GetNumberOfPhysicalMonitorsFromHMONITOR` | 获取物理显示器数量 |
| `GetPhysicalMonitorsFromHMONITOR` | 获取物理显示器句柄 |
| `GetMonitorBrightness` | 获取当前亮度 |
| `SetMonitorBrightness` | 设置亮度 |
| `DestroyPhysicalMonitor` | 释放句柄 |

## Data Models

### MonitorInfo Structure

| 字段 | 类型 | 说明 |
|------|------|------|
| hPhysicalMonitor | HANDLE | 物理显示器句柄 |
| szDescription | WCHAR[128] | 显示器描述文本 |
| dwMinBrightness | DWORD | 硬件支持的最小亮度 |
| dwMaxBrightness | DWORD | 硬件支持的最大亮度 |
| dwCurrentBrightness | DWORD | 当前亮度值 (0-100) |
| bSupportsBrightness | BOOL | DDC/CI 亮度支持标志 |

### Global State

```cpp
std::vector<MonitorInfo> g_Monitors;  // 所有支持的扩展显示器
int g_nCurrentMonitor = -1;           // 当前选中的显示器索引
```



## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: Slider reflects selected monitor brightness

*For any* selected monitor in the list, the brightness slider position SHALL equal that monitor's current brightness value (0-100 scale).

**Validates: Requirements 1.4, 2.1**

### Property 2: Brightness calculation consistency

*For any* slider position (0-100) and monitor with min/max brightness range, the calculated brightness value sent to the monitor SHALL be: `minBrightness + (sliderPos * (maxBrightness - minBrightness) / 100)`.

**Validates: Requirements 2.2**

### Property 3: Label displays correct percentage

*For any* brightness value in range 0-100, the percentage label SHALL display the string "{value}%".

**Validates: Requirements 2.3**

### Property 4: Only DDC/CI capable monitors in list

*For any* monitor in the available monitors list, that monitor SHALL have successfully returned brightness values via GetMonitorBrightness API.

**Validates: Requirements 2.4**

### Property 5: Resource cleanup completeness

*For any* monitor handle acquired during enumeration, that handle SHALL be released via DestroyPhysicalMonitor either immediately (if unsupported) or during application cleanup.

**Validates: Requirements 4.1, 4.2**

### Property 6: Handle validity before DDC/CI operations

*For any* brightness adjustment operation, the system SHALL verify that the monitor handle is valid before calling SetMonitorBrightness, and SHALL re-initialize if invalid.

**Validates: Requirements 5.3, 5.4**

### Property 7: Monitor re-enumeration after system events

*For any* system power event (resume from sleep/hibernation), the system SHALL clear existing monitor handles, re-enumerate all monitors, and update the UI to reflect the current state.

**Validates: Requirements 5.1, 5.2**

## System Event Handling

### Power Management Events

应用程序需要监听 Windows 电源管理事件来处理显示器休眠和系统休眠/恢复：

```cpp
// 在 WndProc 中处理电源事件
case WM_POWERBROADCAST:
    if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND)
    {
        // 系统从休眠/睡眠恢复
        ReinitializeMonitors(hWnd);
    }
    break;
```

### Monitor Handle Validation

在每次 DDC/CI 操作前验证句柄有效性：

```cpp
BOOL SetBrightnessWithValidation(int monitorIndex, DWORD brightness)
{
    if (monitorIndex < 0 || monitorIndex >= g_Monitors.size())
        return FALSE;
    
    MonitorInfo& mon = g_Monitors[monitorIndex];
    
    // 尝试设置亮度
    if (!SetMonitorBrightness(mon.hPhysicalMonitor, brightness))
    {
        // 失败时尝试重新初始化
        ReinitializeMonitors(g_hMainWnd);
        return FALSE;
    }
    return TRUE;
}
```

### Re-initialization Strategy

当检测到句柄失效时的重新初始化流程：

1. 清理所有现有句柄
2. 重新枚举显示器
3. 更新 UI（下拉框和滑动条）
4. 保持用户当前选择（如果该显示器仍然存在）

## Error Handling

| 场景 | 处理方式 |
|------|----------|
| 无扩展显示器 | 显示提示信息，禁用滑动条和下拉框 |
| DDC/CI 不支持 | 跳过该显示器，不加入列表 |
| 亮度设置失败 | 尝试重新初始化显示器，如果仍失败则静默失败 |
| 内存分配失败 | 跳过当前显示器，继续枚举 |
| 系统休眠恢复 | 自动重新枚举显示器并更新 UI |
| 句柄失效 | 检测失败并触发重新初始化 |

## Testing Strategy

### Unit Tests

- 测试 `UpdateBrightnessLabel` 函数的字符串格式化
- 测试亮度值计算逻辑（滑动条位置到实际亮度值的转换）
- 测试 UI 控件创建和初始化

### Property-Based Tests

使用 C++ 属性测试框架（如 RapidCheck）验证：

1. **Property 1**: 模拟不同显示器选择，验证滑动条位置同步
2. **Property 2**: 生成随机滑动条位置和亮度范围，验证计算公式
3. **Property 3**: 生成随机亮度值，验证标签格式
4. **Property 4**: 模拟显示器枚举，验证过滤逻辑
5. **Property 5**: 验证资源释放完整性

### Integration Tests

- 完整的显示器枚举流程测试
- UI 交互流程测试（需要实际硬件或模拟）

