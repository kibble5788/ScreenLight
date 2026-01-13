# Implementation Plan

- [x] 1. Add color temperature control IDs and constants





  - [x] 1.1 Add new control IDs to Resource.h


    - Add IDC_COLORTEMP_SLIDER (1006), IDC_COLORTEMP_LABEL (1007), IDC_COLORTEMP_TITLE (1008)
    - _Requirements: 1.1, 3.1_
  - [x] 1.2 Add color temperature constants to ScreenLight.cpp


    - Define COLOR_TEMP_MIN (3000), COLOR_TEMP_MAX (6500), COLOR_TEMP_DEFAULT (6500)
    - Add global control handles: g_hColorTempSlider, g_hColorTempLabel, g_hColorTempTitle
    - _Requirements: 1.3, 1.4_

- [x] 2. Extend MonitorInfo structure for color temperature






  - [x] 2.1 Add color temperature fields to MonitorInfo struct

    - Add nColorTemperature (int) for current color temperature
    - Add wOriginalGammaRamp[3][256] (WORD) for original Gamma Ramp storage
    - Add hMonitorDC (HDC) for monitor device context
    - _Requirements: 2.3, 5.1_

- [x] 3. Implement color temperature calculation functions





  - [x] 3.1 Implement CalculateColorTempRGB function


    - Calculate RGB coefficients from Kelvin value using Tanner Helland algorithm
    - Ensure output values are clamped to [0.0, 1.0] range
    - _Requirements: 5.2_
  - [ ]* 3.2 Write property test for RGB coefficient bounds
    - **Property 3: RGB coefficient bounds**
    - **Validates: Requirements 5.2**


  - [x] 3.3 Implement SliderPosToKelvin and KelvinToSliderPos functions
    - Linear mapping between slider position (0-100) and Kelvin (3000-6500)
    - _Requirements: 1.2_
  - [ ]* 3.4 Write property test for slider-Kelvin round-trip
    - **Property 2: Slider position to Kelvin round-trip**
    - **Validates: Requirements 1.2**

- [x] 4. Implement Gamma Ramp management functions







  - [x] 4.1 Implement SaveOriginalGammaRamp function





    - Get monitor DC using CreateDC or EnumDisplayMonitors
    - Call GetDeviceGammaRamp to save original values


    - Store in MonitorInfo.wOriginalGammaRamp
    - _Requirements: 5.1_
  - [x] 4.2 Implement SetColorTemperature function





    - Calculate RGB coefficients using CalculateColorTempRGB
    - Build Gamma Ramp array with scaled values
    - Call SetDeviceGammaRamp
    - Handle failure by preserving previous state


    - _Requirements: 1.2, 5.2, 5.3_
  - [ ]* 4.3 Write property test for state preservation on API failure
    - **Property 6: Color temperature state preservation on API failure**
    - **Validates: Requirements 5.3**
  - [x] 4.4 Implement RestoreOriginalGammaRamp function





    - Restore saved Gamma Ramp values for each monitor
    - Release monitor DC handles
    - _Requirements: 4.1_
  - [ ]* 4.5 Write property test for Gamma Ramp restoration
    - **Property 5: Original Gamma Ramp restoration**
    - **Validates: Requirements 4.1, 5.1**

- [x] 5. Checkpoint - Make sure all tests are passing





  - Ensure all tests pass, ask the user if questions arise.

- [x] 6. Update UI to include color temperature controls





  - [x] 6.1 Modify InitInstance to increase window height


    - Change window height from 180 to approximately 220 pixels
    - _Requirements: 3.3_
  - [x] 6.2 Update CreateControls to add color temperature UI elements


    - Add "色温:" label at Y=95
    - Add color temperature slider (TRACKBAR_CLASS, range 0-100) at Y=95
    - Add Kelvin label (e.g., "6500K") at Y=100
    - Initialize slider to default position (100 = 6500K)
    - _Requirements: 1.1, 3.1, 3.2_
  - [x] 6.3 Implement UpdateColorTempLabel function


    - Convert slider position to Kelvin
    - Format as "{value}K" string
    - Update label text
    - _Requirements: 1.5, 3.2_
  - [ ]* 6.4 Write property test for label formatting
    - **Property 1: Color temperature label format**
    - **Validates: Requirements 1.5, 3.2**
  - [x] 6.5 Move autostart checkbox down to accommodate new controls

    - Adjust Y position of g_hAutoStartCheck
    - _Requirements: 3.3_


- [x] 7. Implement color temperature control logic




  - [x] 7.1 Handle color temperature slider movement (WM_HSCROLL)


    - Detect slider source (g_hColorTempSlider)
    - Get slider position and convert to Kelvin
    - Call SetColorTemperature for current monitor
    - Update label
    - Update MonitorInfo.nColorTemperature on success
    - _Requirements: 1.2, 2.2_
  - [ ]* 7.2 Write property test for monitor isolation
    - **Property 4: Monitor-specific color temperature isolation**
    - **Validates: Requirements 2.2**
  - [x] 7.3 Update monitor selection handler (CBN_SELCHANGE)


    - Update color temperature slider to reflect selected monitor's setting
    - Update color temperature label
    - _Requirements: 2.1_
  - [ ]* 7.4 Write property test for slider synchronization
    - **Property 7: Slider synchronization on monitor selection**
    - **Validates: Requirements 2.1**
  - [x] 7.5 Handle double-click on color temperature slider


    - Add WM_LBUTTONDBLCLK handler or subclass slider
    - Reset to default value (6500K)
    - _Requirements: 4.2_

- [x] 8. Integrate color temperature with monitor lifecycle





  - [x] 8.1 Update InitMonitors to initialize color temperature


    - Save original Gamma Ramp for each monitor
    - Set default color temperature (6500K)
    - _Requirements: 5.1_
  - [x] 8.2 Update CleanupMonitors to restore Gamma Ramp


    - Call RestoreOriginalGammaRamp before releasing handles
    - _Requirements: 4.1_

  - [x] 8.3 Update ReinitializeMonitors to handle color temperature

    - Save current color temperature settings before cleanup
    - Restore color temperature after re-enumeration
    - _Requirements: 5.4_


  - [ ] 8.4 Update WM_POWERBROADCAST handler



    - Reapply color temperature settings after system resume
    - _Requirements: 5.4_

- [ ] 9. Final Checkpoint - Make sure all tests are passing
  - Ensure all tests pass, ask the user if questions arise.
