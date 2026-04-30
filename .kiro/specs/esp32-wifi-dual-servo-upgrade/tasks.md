# Implementation Plan: ESP32 WiFi Dual-Servo Upgrade

## Overview

This implementation plan migrates the fire-fighting robot from Arduino Uno + Bluetooth to ESP32 + WiFi with dual-servo control. The implementation follows a sequential architecture with all code in a single `main.cpp` file. The plan builds incrementally from hardware configuration through communication setup, manual control, and finally autonomous fire-fighting logic.

## Tasks

- [x] 1. Update PlatformIO configuration for ESP32 platform
  - Modify `platformio.ini` to target ESP32 board (esp32dev)
  - Change platform from `atmelavr` to `espressif32`
  - Update Servo library dependency to ESP32-compatible version
  - Remove SoftwareSerial dependency (not needed for ESP32)
  - Verify project compiles for ESP32 target
  - _Requirements: 1.8, 14.1, 14.2, 14.3, 14.4, 14.5_

- [x] 2. Set up configuration section and pin assignments
  - [x] 2.1 Create USER CONFIGURABLE SECTION at top of main.cpp
    - Define WiFi credentials (SSID: "FireFighter_Robot", password: "robot12345")
    - Define UDP port (8888)
    - Define motor driver pins (IN1=25, IN2=26, IN3=27, IN4=14)
    - Define pump relay pin (13)
    - Define pan servo pin (18) and tilt servo pin (19)
    - Define flame sensor pins (left=34, center=35, right=32)
    - Define servo angle constants (pan: 25/90/130, tilt: 60/90/120)
    - Define flame sensor thresholds (detection=700, approach=35)
    - Define timing constants (turn duration=500ms, sweep delay=1000ms)
    - _Requirements: 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 12.1, 12.2, 12.3, 12.4, 12.5, 12.6_

  - [x] 2.2 Define command protocol constants
    - Define movement commands (F, B, L, R, S)
    - Define pump toggle command (W)
    - Define servo commands (Z, X, V, C)
    - Define mode commands (M, A)
    - _Requirements: 5.1, 5.2, 5.3, 5.4, 5.5, 6.1, 4.3, 4.4, 4.5, 4.6, 7.3, 7.4, 13.1, 13.2, 13.3, 13.4, 13.5_

  - [x] 2.3 Declare global state variables
    - Declare WiFiUDP object for UDP server
    - Declare Servo objects for pan and tilt servos
    - Declare boolean for manual/autonomous mode (initialize to true)
    - Declare boolean for pump state (initialize to false)
    - _Requirements: 7.1, 7.2, 6.2_

- [x] 3. Implement WiFi Access Point setup
  - [x] 3.1 Write setupWiFiAP() function
    - Initialize WiFi in Access Point mode with configured SSID and password
    - Configure static IP address (192.168.4.1)
    - Set subnet mask (255.255.255.0)
    - Implement retry logic (3 attempts with 1 second delay)
    - Log success/failure to Serial monitor
    - Halt execution if AP fails to start after retries
    - _Requirements: 2.1, 2.2, 2.3, 2.4, 15.6_

  - [x] 3.2 Call setupWiFiAP() in setup() function
    - Call after Serial.begin() but before UDP server setup
    - _Requirements: 2.1, 15.6_

- [x] 4. Implement UDP server setup and command reception
  - [x] 4.1 Write setupUDPServer() function
    - Initialize UDP socket on port 8888
    - Implement retry logic (3 attempts)
    - Log success/failure to Serial monitor
    - Halt execution if UDP server fails to start
    - _Requirements: 3.1, 3.5, 15.7_

  - [x] 4.2 Write receiveUDPCommand() function
    - Implement non-blocking parsePacket() check
    - Return '\0' if no packet available
    - Read single character from packet if length == 1
    - Ignore packets with length != 1
    - Return command character
    - _Requirements: 3.2, 3.3, 3.4_

  - [x] 4.3 Call setupUDPServer() in setup() function
    - Call after setupWiFiAP() completes
    - _Requirements: 3.1, 15.7_

- [ ] 5. Checkpoint - Verify WiFi and UDP communication
  - Ensure all tests pass, ask the user if questions arise.

- [x] 6. Implement motor control functions
  - [x] 6.1 Write motor control helper functions
    - Implement stopMotors() - set all IN pins LOW
    - Implement moveForward() - set IN1=HIGH, IN2=LOW, IN3=HIGH, IN4=LOW
    - Implement moveBackward() - set IN1=LOW, IN2=HIGH, IN3=LOW, IN4=HIGH
    - Implement turnLeft() - set IN1=LOW, IN2=HIGH, IN3=HIGH, IN4=LOW
    - Implement turnRight() - set IN1=HIGH, IN2=LOW, IN3=LOW, IN4=HIGH
    - _Requirements: 5.1, 5.2, 5.3, 5.4, 5.5, 5.6_

  - [x] 6.2 Initialize motor pins in setup() function
    - Set all motor pins (IN1-IN4) as OUTPUT
    - Call stopMotors() to initialize to safe state
    - _Requirements: 1.3, 15.1, 15.2_

- [x] 7. Implement pump relay control functions
  - [x] 7.1 Write pump control helper functions
    - Implement pumpOn() - set relay pin LOW (assuming active-LOW relay)
    - Implement pumpOff() - set relay pin HIGH
    - Implement togglePump() - toggle pumpState boolean and call pumpOn()/pumpOff()
    - _Requirements: 6.1, 6.3, 6.4_

  - [x] 7.2 Initialize pump relay in setup() function
    - Set pump relay pin as OUTPUT
    - Call pumpOff() to initialize to off state
    - _Requirements: 1.5, 6.2, 15.3_

- [x] 8. Implement dual servo control functions
  - [x] 8.1 Write servo control helper functions
    - Implement initializeServos() - attach servos to pins, set both to center (90°)
    - Implement setPanServo(int angle) - write angle to pan servo
    - Implement setTiltServo(int angle) - write angle to tilt servo
    - Implement panLeft() - call setPanServo(PAN_LEFT_ANGLE)
    - Implement panCenter() - call setPanServo(PAN_CENTER_ANGLE)
    - Implement panRight() - call setPanServo(PAN_RIGHT_ANGLE)
    - Implement tiltDown() - call setTiltServo(TILT_DOWN_ANGLE)
    - Implement tiltCenter() - call setTiltServo(TILT_CENTER_ANGLE)
    - Implement tiltUp() - call setTiltServo(TILT_UP_ANGLE)
    - _Requirements: 4.1, 4.2, 4.3, 4.4, 4.5, 4.6, 4.9, 4.10_

  - [x] 8.2 Call initializeServos() in setup() function
    - Call after pin initialization
    - Verify both servos move to center position
    - _Requirements: 1.6, 1.7, 4.7, 4.8, 15.4, 15.5_

- [x] 9. Implement manual mode command handler
  - [x] 9.1 Write handleManualMode() function
    - Call receiveUDPCommand() to get command character
    - If command is '\0', return immediately (no command)
    - Use switch statement to handle commands:
      - 'F' → call moveForward()
      - 'B' → call moveBackward()
      - 'L' → call turnLeft()
      - 'R' → call turnRight()
      - 'S' → call stopMotors()
      - 'W' → call togglePump()
      - 'Z' → call panLeft()
      - 'X' → call panRight()
      - 'V' → call tiltDown()
      - 'C' → call tiltUp()
      - 'M' → set manualMode = true
      - 'A' → set manualMode = false, call stopMotors()
      - default → ignore (invalid command)
    - _Requirements: 5.1, 5.2, 5.3, 5.4, 5.5, 5.7, 6.1, 4.3, 4.4, 4.5, 4.6, 7.3, 7.4, 7.5_

  - [x] 9.2 Integrate handleManualMode() into main loop
    - In loop(), check if manualMode == true
    - If true, call handleManualMode()
    - _Requirements: 7.5, 7.7_

- [x] 10. Checkpoint - Test manual mode functionality
  - Ensure all tests pass, ask the user if questions arise.

- [x] 11. Implement flame sensor reading functions
  - [x] 11.1 Write flame sensor data structures
    - Define FlameReadings struct with int left, center, right fields
    - Define FireDirection enum (NO_FIRE, FIRE_LEFT, FIRE_CENTER, FIRE_RIGHT)
    - _Requirements: 8.1_

  - [x] 11.2 Write readFlameSensors() function
    - Read analogRead() from FLAME_LEFT_PIN, FLAME_CENTER_PIN, FLAME_RIGHT_PIN
    - Return FlameReadings struct with all three values
    - _Requirements: 1.4, 8.1_

  - [x] 11.3 Write analyzeFireDirection() function
    - Accept FlameReadings parameter
    - Check if any sensor < FIRE_DETECTION_THRESHOLD
    - If no sensor below threshold, return NO_FIRE
    - Find sensor with lowest reading
    - Return FIRE_LEFT if left is lowest
    - Return FIRE_RIGHT if right is lowest
    - Return FIRE_CENTER if center is lowest
    - _Requirements: 8.2, 8.3, 8.4, 8.5, 8.6_

  - [x] 11.4 Initialize flame sensor pins in setup()
    - Set all flame sensor pins as INPUT (note: ADC pins are input-only on ESP32)
    - _Requirements: 1.4, 15.1_

- [x] 12. Implement autonomous fire approach logic
  - [x] 12.1 Write autonomous navigation function
    - Accept FireDirection parameter
    - If FIRE_CENTER:
      - Read center sensor continuously
      - While reading < FIRE_DETECTION_THRESHOLD and > FIRE_APPROACH_THRESHOLD:
        - Call moveForward()
      - Call stopMotors() when threshold reached
    - If FIRE_LEFT:
      - Call turnLeft()
      - Delay for TURN_DURATION_MS (500ms)
      - Call stopMotors()
    - If FIRE_RIGHT:
      - Call turnRight()
      - Delay for TURN_DURATION_MS (500ms)
      - Call stopMotors()
    - If NO_FIRE:
      - Call stopMotors()
    - _Requirements: 9.1, 9.2, 9.3, 9.4, 9.5_

- [x] 13. Implement autonomous fire suppression logic
  - [x] 13.1 Write servo sweep pattern function
    - Call panLeft(), delay SWEEP_DELAY_MS (1000ms)
    - Call panCenter(), delay SWEEP_DELAY_MS
    - Call panRight(), delay SWEEP_DELAY_MS
    - Call panCenter(), delay SWEEP_DELAY_MS
    - _Requirements: 10.3_

  - [x] 13.2 Write fire suppression function
    - Accept FlameReadings parameter
    - If center sensor < FIRE_APPROACH_THRESHOLD:
      - Call pumpOn()
      - While center sensor < FIRE_DETECTION_THRESHOLD:
        - Call servo sweep pattern function
        - Read center sensor
      - Call pumpOff()
      - Return true (fire suppressed)
    - Else:
      - Return false (not close enough)
    - _Requirements: 10.1, 10.2, 10.3, 10.4, 10.5_

- [x] 14. Implement autonomous mode state machine
  - [x] 14.1 Write handleAutonomousMode() function
    - Call readFlameSensors() to get current readings
    - Call analyzeFireDirection() to determine fire location
    - If fire detected (not NO_FIRE):
      - Call autonomous navigation function with fire direction
      - If fire is FIRE_CENTER:
        - Call fire suppression function
    - If no fire detected:
      - Call stopMotors()
      - Ensure pump is off
    - _Requirements: 7.6, 8.1, 8.2, 9.1, 9.2, 9.3, 9.4, 9.5, 10.1, 10.2, 10.3, 10.4, 10.5_

  - [x] 14.2 Integrate handleAutonomousMode() into main loop
    - In loop(), check if manualMode == false
    - If false, call handleAutonomousMode()
    - _Requirements: 7.6_

- [x] 15. Implement mode switching logic
  - [x] 15.1 Write setManualMode() function
    - Set manualMode = true
    - Call stopMotors() to halt any autonomous movement
    - Call pumpOff() to ensure pump is off
    - Log mode change to Serial
    - _Requirements: 7.3, 7.5_

  - [x] 15.2 Write setAutonomousMode() function
    - Set manualMode = false
    - Call stopMotors() to clear any manual movement
    - Log mode change to Serial
    - _Requirements: 7.4, 7.6_

  - [x] 15.3 Update command handler to use mode switching functions
    - In handleManualMode(), replace direct manualMode assignment with function calls
    - 'M' command → call setManualMode()
    - 'A' command → call setAutonomousMode()
    - _Requirements: 7.3, 7.4_

- [x] 16. Complete setup() function initialization sequence
  - [x] 16.1 Implement complete setup() function
    - Initialize Serial communication (9600 baud)
    - Call setupWiFiAP()
    - Call setupUDPServer()
    - Initialize motor pins and call stopMotors()
    - Initialize pump relay pin and call pumpOff()
    - Initialize flame sensor pins
    - Call initializeServos()
    - Set manualMode = true
    - Log "FireFighter Robot Initialized" to Serial
    - _Requirements: 15.1, 15.2, 15.3, 15.4, 15.5, 15.6, 15.7, 15.8, 7.2_

- [x] 17. Complete loop() function with mode dispatcher
  - [x] 17.1 Implement main loop() function
    - Check manualMode boolean
    - If manualMode == true, call handleManualMode()
    - If manualMode == false, call handleAutonomousMode()
    - No delay (non-blocking loop)
    - _Requirements: 7.5, 7.6, 7.7_

- [x] 18. Remove legacy Arduino Uno code
  - [x] 18.1 Clean up obsolete code from main.cpp
    - Remove `#include <SoftwareSerial.h>`
    - Remove SoftwareSerial object declaration
    - Remove MODE_SWITCH_PIN definition and digitalRead logic
    - Remove legacy servo angle commands (0-9)
    - Remove CMD_START_FIGHT and CMD_STOP_FIGHT definitions
    - Remove firefightingSequence() function (replaced by new autonomous logic)
    - Remove old handleManualBluetooth() function
    - Remove old handleAutomaticFireMode() function
    - _Requirements: 11.1, 11.2, 11.3, 11.4, 13.6_

- [x] 19. Final checkpoint - Integration testing and calibration
  - Ensure all tests pass, ask the user if questions arise.

## Notes

- All tasks reference specific requirements for traceability
- Implementation follows sequential architecture (no RTOS)
- All code resides in single main.cpp file per requirement 11.1-11.4
- Checkpoints ensure incremental validation at key milestones
- Pin assignments avoid ESP32 boot-mode pins (0, 2, 15) and use ADC1 for flame sensors
- WiFi and UDP setup includes retry logic and error handling
- Mode switching immediately stops motors for safety
- Autonomous mode implements detect → navigate → approach → suppress sequence
- Configuration section at top of file allows easy tuning without code changes
