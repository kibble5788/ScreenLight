# Requirements Document

## Introduction

ScreenLight 应用程序需要扩展功能，增加屏幕色温调节滑块。色温调节允许用户调整显示器的色彩温度，从暖色调（偏黄/橙）到冷色调（偏蓝），以减少蓝光对眼睛的刺激，特别是在夜间使用时。该功能通过 Windows Gamma Ramp API 实现软件级别的色温调节。

## Glossary

- **色温 (Color Temperature)**: 以开尔文 (K) 为单位的色彩温度，较低值（如 3000K）呈暖色调，较高值（如 6500K）呈冷色调
- **Gamma Ramp**: Windows 显示系统中用于调整显示器颜色输出的查找表
- **暖色调**: 偏黄/橙的色彩，色温值较低，减少蓝光
- **冷色调**: 偏蓝的色彩，色温值较高，接近日光
- **蓝光过滤**: 通过降低蓝色通道输出来减少屏幕蓝光的技术

## Requirements

### Requirement 1

**User Story:** As a user, I want to adjust the screen color temperature, so that I can reduce eye strain and blue light exposure, especially during nighttime use.

#### Acceptance Criteria

1. WHEN the application window is displayed THEN the ScreenLight SHALL show a color temperature slider below the brightness slider
2. WHEN a user drags the color temperature slider THEN the ScreenLight SHALL adjust the display's color temperature in real-time using Gamma Ramp API
3. WHEN the color temperature slider is at maximum (right) THEN the ScreenLight SHALL display normal/cool colors (approximately 6500K)
4. WHEN the color temperature slider is at minimum (left) THEN the ScreenLight SHALL display warm colors (approximately 3000K)
5. WHEN the color temperature value changes THEN the ScreenLight SHALL update a label showing the current temperature value in Kelvin

### Requirement 2

**User Story:** As a user, I want the color temperature setting to apply to my selected monitor, so that I can customize each display independently.

#### Acceptance Criteria

1. WHEN a user selects a different monitor from the dropdown THEN the ScreenLight SHALL update the color temperature slider to reflect that monitor's current color temperature setting
2. WHEN a user adjusts the color temperature slider THEN the ScreenLight SHALL apply the change only to the currently selected monitor
3. WHEN the application stores color temperature settings THEN the ScreenLight SHALL maintain separate settings for each detected monitor

### Requirement 3

**User Story:** As a user, I want the color temperature interface to be consistent with the existing brightness control, so that I can easily understand and use both features.

#### Acceptance Criteria

1. WHEN the color temperature slider is rendered THEN the ScreenLight SHALL use the same visual style as the brightness slider
2. WHEN the color temperature label is displayed THEN the ScreenLight SHALL show the value in Kelvin format (e.g., "5000K")
3. WHEN the window is resized to accommodate the new control THEN the ScreenLight SHALL maintain a clean, organized layout with proper spacing

### Requirement 4

**User Story:** As a user, I want to reset the color temperature to default, so that I can quickly return to normal display colors.

#### Acceptance Criteria

1. WHEN the application exits THEN the ScreenLight SHALL restore the original Gamma Ramp settings for all monitors
2. WHEN a user double-clicks the color temperature slider THEN the ScreenLight SHALL reset the color temperature to the default value (6500K)

### Requirement 5

**User Story:** As a developer, I want proper Gamma Ramp management, so that the application does not corrupt display settings.

#### Acceptance Criteria

1. WHEN the application starts THEN the ScreenLight SHALL save the original Gamma Ramp for each monitor
2. WHEN applying color temperature changes THEN the ScreenLight SHALL calculate and set appropriate RGB gamma values based on the target color temperature
3. WHEN the Gamma Ramp API call fails THEN the ScreenLight SHALL log the error and maintain the previous color temperature state
4. WHEN the system resumes from sleep THEN the ScreenLight SHALL reapply the current color temperature settings
