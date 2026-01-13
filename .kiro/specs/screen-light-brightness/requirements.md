# Requirements Document

## Introduction

ScreenLight 是一个 Windows 桌面应用程序，用于调节外接扩展显示器的亮度。程序通过 DDC/CI 协议与显示器通信，提供直观的滑动条界面让用户实时调整扩展显示器的亮度。

## Glossary

- **DDC/CI (Display Data Channel Command Interface)**: 显示器与计算机之间的通信协议，允许软件直接控制显示器的硬件设置
- **扩展显示器**: 非主显示器的外接显示器
- **物理显示器句柄**: Windows API 用于标识和操作物理显示器的句柄
- **亮度值**: 显示器亮度的数值表示，范围由显示器硬件决定

## Requirements

### Requirement 1

**User Story:** As a user, I want to detect and select extended monitors, so that I can choose which monitor's brightness to adjust.

#### Acceptance Criteria

1. WHEN the application starts THEN the ScreenLight SHALL enumerate all connected displays and identify non-primary monitors
2. WHEN extended monitors are detected THEN the ScreenLight SHALL display a dropdown list containing all available extended monitors
3. WHEN no extended monitors are detected THEN the ScreenLight SHALL display a message indicating no supported extended monitors were found
4. WHEN a user selects a different monitor from the dropdown THEN the ScreenLight SHALL update the brightness slider to reflect that monitor's current brightness

### Requirement 2

**User Story:** As a user, I want to view and adjust the brightness of my extended monitor, so that I can set it to a comfortable level.

#### Acceptance Criteria

1. WHEN an extended monitor is selected THEN the ScreenLight SHALL retrieve and display the current brightness value on the slider
2. WHEN a user drags the brightness slider THEN the ScreenLight SHALL send the new brightness value to the selected monitor via DDC/CI
3. WHEN the brightness value changes THEN the ScreenLight SHALL update the percentage label to show the current brightness level
4. WHEN the monitor does not support DDC/CI brightness control THEN the ScreenLight SHALL exclude that monitor from the available list

### Requirement 3

**User Story:** As a user, I want a simple and intuitive interface, so that I can easily adjust brightness without confusion.

#### Acceptance Criteria

1. WHEN the application window is displayed THEN the ScreenLight SHALL show a fixed-size window (approximately 420x150 pixels) with a clean layout
2. WHEN the interface is rendered THEN the ScreenLight SHALL display a monitor selection dropdown, a brightness slider (range 0-100), and a percentage label
3. WHEN the user interacts with the slider THEN the ScreenLight SHALL provide real-time visual feedback through the percentage label

### Requirement 4

**User Story:** As a developer, I want proper resource management, so that the application does not leak system resources.

#### Acceptance Criteria

1. WHEN the application exits THEN the ScreenLight SHALL release all physical monitor handles using DestroyPhysicalMonitor
2. WHEN a monitor does not support brightness control THEN the ScreenLight SHALL immediately release its handle
3. WHEN enumerating monitors THEN the ScreenLight SHALL properly allocate and deallocate memory for monitor structures

### Requirement 5

**User Story:** As a user, I want brightness control to work reliably after system events, so that I can adjust brightness even after the monitor wakes from sleep or the system restarts.

#### Acceptance Criteria

1. WHEN the monitor wakes from sleep or power-saving mode THEN the ScreenLight SHALL re-establish DDC/CI communication and restore brightness control functionality
2. WHEN the system resumes from sleep or hibernation THEN the ScreenLight SHALL re-enumerate monitors and update the monitor list
3. WHEN a monitor handle becomes invalid due to system events THEN the ScreenLight SHALL detect the failure and attempt to re-acquire valid handles
4. WHEN the user attempts to adjust brightness after a system event THEN the ScreenLight SHALL verify handle validity before sending DDC/CI commands

