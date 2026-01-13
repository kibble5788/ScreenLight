# Implementation Plan

- [x] 1. Set up project structure and dependencies





  - [x] 1.1 Configure project to link Dxva2.lib and Comctl32.lib


    - Add `#pragma comment(lib, "Dxva2.lib")` and `#pragma comment(lib, "Comctl32.lib")`
    - Include required headers: `highlevelmonitorconfigurationapi.h`, `physicalmonitorenumerationapi.h`, `commctrl.h`
    - _Requirements: 2.2_
  - [x] 1.2 Define control IDs in Resource.h


    - Add IDC_BRIGHTNESS_SLIDER, IDC_BRIGHTNESS_LABEL, IDC_MONITOR_COMBO
    - _Requirements: 3.2_

- [x] 2. Implement Monitor Manager





  - [x] 2.1 Define MonitorInfo structure

    - Create struct with hPhysicalMonitor, szDescription, brightness values, and support flag
    - _Requirements: 2.1, 2.4_
  - [x] 2.2 Implement MonitorEnumProc callback

    - Skip primary monitors using MONITORINFOF_PRIMARY flag
    - Get physical monitor handles via GetPhysicalMonitorsFromHMONITOR
    - Test DDC/CI support via GetMonitorBrightness
    - Only add monitors that support brightness control
    - _Requirements: 1.1, 1.2, 2.4_
  - [ ]* 2.3 Write property test for DDC/CI filtering
    - **Property 4: Only DDC/CI capable monitors in list**
    - **Validates: Requirements 2.4**

  - [x] 2.4 Implement InitMonitors function
    - Clear existing monitors list
    - Call EnumDisplayMonitors with callback
    - Return success if at least one monitor found

    - _Requirements: 1.1_
  - [x] 2.5 Implement CleanupMonitors function
    - Iterate all monitors and call DestroyPhysicalMonitor
    - Clear the monitors vector
    - _Requirements: 4.1, 4.2_
  - [ ]* 2.6 Write property test for resource cleanup
    - **Property 5: Resource cleanup completeness**
    - **Validates: Requirements 4.1, 4.2**

- [x] 3. Implement UI Layer





  - [x] 3.1 Create main window with fixed size


    - Set window style to non-resizable (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX)
    - Size approximately 420x150 pixels
    - _Requirements: 3.1_
  - [x] 3.2 Implement CreateControls function


    - Create monitor selection dropdown (COMBOBOX)
    - Create brightness slider (TRACKBAR_CLASS, range 0-100)
    - Create percentage label (STATIC)
    - Populate dropdown with detected monitors
    - _Requirements: 3.2, 1.2_
  - [x] 3.3 Implement UpdateBrightnessLabel function


    - Format brightness value as "{value}%" string
    - Update label text
    - _Requirements: 2.3_
  - [ ]* 3.4 Write property test for label formatting
    - **Property 3: Label displays correct percentage**
    - **Validates: Requirements 2.3**

- [x] 4. Checkpoint - Make sure all tests are passing





  - Ensure all tests pass, ask the user if questions arise.

- [x] 5. Implement brightness control logic





  - [x] 5.1 Handle monitor selection change (CBN_SELCHANGE)

    - Update g_nCurrentMonitor index
    - Set slider position to selected monitor's brightness
    - Update label
    - _Requirements: 1.4_
  - [ ]* 5.2 Write property test for slider synchronization
    - **Property 1: Slider reflects selected monitor brightness**
    - **Validates: Requirements 1.4, 2.1**
  - [x] 5.3 Handle slider movement (WM_HSCROLL)

    - Get current slider position
    - Calculate actual brightness value using formula
    - Call SetMonitorBrightness
    - Update label
    - _Requirements: 2.2, 2.3_
  - [ ]* 5.4 Write property test for brightness calculation
    - **Property 2: Brightness calculation consistency**
    - **Validates: Requirements 2.2**

- [x] 6. Implement error handling





  - [x] 6.1 Handle no monitors detected case


    - Display message in dropdown
    - Disable slider and dropdown
    - _Requirements: 1.3_
  - [x] 6.2 Handle WM_DESTROY for cleanup


    - Call CleanupMonitors before PostQuitMessage
    - _Requirements: 4.1_

- [-] 7. Implement system event handling for monitor re-initialization






  - [x] 7.1 Add WM_POWERBROADCAST message handler


    - Handle PBT_APMRESUMEAUTOMATIC and PBT_APMRESUMESUSPEND events
    - Call re-initialization function when system resumes from sleep/hibernation
    - _Requirements: 5.2_



  - [ ] 7.2 Implement ReinitializeMonitors function
    - Save current monitor selection index
    - Call CleanupMonitors to release existing handles
    - Call InitMonitors to re-enumerate displays
    - Update combo box with new monitor list
    - Restore previous selection if monitor still exists, otherwise select first monitor
    - Update slider and label to reflect current state
    - _Requirements: 5.1, 5.2_

  - [ ]* 7.3 Write property test for monitor re-enumeration
    - **Property 7: Monitor re-enumeration after system events**

    - **Validates: Requirements 5.1, 5.2**

  - [x] 7.4 Implement SetBrightnessWithValidation function

    - Validate monitor index is in range
    - Attempt to set brightness via SetMonitorBrightness
    - If SetMonitorBrightness fails, call ReinitializeMonitors
    - Return success/failure status
    - _Requirements: 5.3, 5.4_




  - [ ] 7.5 Update WM_HSCROLL handler to use validated brightness setting
    - Replace direct SetMonitorBrightness call with SetBrightnessWithValidation
    - Handle failure case gracefully
    - _Requirements: 5.3, 5.4_

  - [ ]* 7.6 Write property test for handle validation
    - **Property 6: Handle validity before DDC/CI operations**
    - **Validates: Requirements 5.3, 5.4**

- [ ] 8. Final Checkpoint - Make sure all tests are passing
  - Ensure all tests pass, ask the user if questions arise.

