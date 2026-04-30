# Requirements Document

## Introduction

This document specifies the requirements for migrating a fire-fighting robot from Arduino Uno with Bluetooth communication and single-axis water pump control to ESP32 with WiFi communication and dual-axis (pan/tilt) water pump control. The migration preserves the autonomous fire-fighting logic while upgrading the communication protocol and adding vertical water pump control capability.

## Glossary

- **Robot_System**: The complete fire-fighting robot including microcontroller, sensors, motors, servos, and pump
- **ESP32_Controller**: The ESP32 microcontroller that replaces the Arduino Uno
- **WiFi_Module**: The ESP32's built-in WiFi capability operating in Access Point mode
- **UDP_Server**: The UDP socket server running on ESP32 listening on port 8888
- **Mobile_App**: The Flutter mobile application that sends control commands via UDP
- **Pan_Servo**: Servo motor controlling horizontal (left/right) water pump direction (Servo 1)
- **Tilt_Servo**: Servo motor controlling vertical (up/down) water pump direction (Servo 2)
- **Flame_Sensor_Array**: The three flame sensors (left, center, right) on analog pins
- **Motor_Driver**: The H-bridge motor driver controlling robot movement (4 pins: IN1-IN4)
- **Pump_Relay**: The relay controlling water pump on/off state
- **Autonomous_Mode**: Operating mode where the robot automatically detects and fights fires
- **Manual_Mode**: Operating mode where the robot is controlled via mobile app commands
- **Command_Protocol**: Single-character UDP commands for robot control
- **Access_Point**: WiFi hotspot created by ESP32 at IP 192.168.4.1

## Requirements

### Requirement 1: ESP32 Hardware Migration

**User Story:** As a robot developer, I want to migrate from Arduino Uno to ESP32, so that I can use WiFi communication and support dual-servo control.

#### Acceptance Criteria

1. THE ESP32_Controller SHALL replace the Arduino Uno as the main microcontroller
2. THE Robot_System SHALL use ESP32-compatible pin assignments for all peripherals
3. THE ESP32_Controller SHALL control the Motor_Driver using 4 digital output pins (IN1-IN4)
4. THE ESP32_Controller SHALL read the Flame_Sensor_Array using 3 analog input pins
5. THE ESP32_Controller SHALL control the Pump_Relay using 1 digital output pin
6. THE ESP32_Controller SHALL control the Pan_Servo using 1 PWM-capable pin
7. THE ESP32_Controller SHALL control the Tilt_Servo using 1 PWM-capable pin
8. THE Robot_System SHALL compile and run on ESP32 platform using PlatformIO
9. THE Robot_System SHALL NOT use FreeRTOS tasks (single-file sequential implementation)

### Requirement 2: WiFi Access Point Configuration

**User Story:** As a robot operator, I want the robot to create its own WiFi hotspot, so that I can connect my mobile device directly without requiring external network infrastructure.

#### Acceptance Criteria

1. WHEN the ESP32_Controller starts, THE WiFi_Module SHALL create an Access_Point with a configured SSID
2. THE Access_Point SHALL use a configured password for WPA2 security
3. THE Access_Point SHALL assign itself the static IP address 192.168.4.1
4. THE Access_Point SHALL remain active continuously during robot operation
5. THE WiFi_Module SHALL allow at least one client connection simultaneously

### Requirement 3: UDP Communication Server

**User Story:** As a mobile app developer, I want to send commands via UDP protocol, so that I can achieve low-latency robot control.

#### Acceptance Criteria

1. WHEN the Access_Point is active, THE UDP_Server SHALL listen on port 8888
2. WHEN a UDP packet is received, THE UDP_Server SHALL extract the command character from the packet payload
3. THE UDP_Server SHALL process single-character commands from the Command_Protocol
4. THE UDP_Server SHALL respond to commands within 50 milliseconds of receipt
5. IF an invalid command is received, THEN THE UDP_Server SHALL ignore the command and continue listening

### Requirement 4: Dual-Axis Water Pump Control

**User Story:** As a robot operator, I want to control water pump direction in both horizontal and vertical axes, so that I can aim water precisely at fires.

#### Acceptance Criteria

1. THE Pan_Servo SHALL control horizontal water pump direction with range 0-180 degrees
2. THE Tilt_Servo SHALL control vertical water pump direction with range 0-180 degrees
3. WHEN command 'Z' is received, THE Pan_Servo SHALL move to the left position (25 degrees)
4. WHEN command 'X' is received, THE Pan_Servo SHALL move to the right position (130 degrees)
5. WHEN command 'V' is received, THE Tilt_Servo SHALL move to the down position (configurable angle defined as TILT_DOWN_ANGLE)
6. WHEN command 'C' is received, THE Tilt_Servo SHALL move to the up position (configurable angle defined as TILT_UP_ANGLE)
7. THE Pan_Servo SHALL initialize to center position (90 degrees) at startup
8. THE Tilt_Servo SHALL initialize to center position (90 degrees) at startup
9. WHEN no servo command is active, THE Pan_Servo SHALL maintain its last commanded position
10. WHEN no servo command is active, THE Tilt_Servo SHALL maintain its last commanded position

### Requirement 5: Movement Command Protocol

**User Story:** As a mobile app user, I want to control robot movement using simple commands, so that I can navigate the robot to fire locations.

#### Acceptance Criteria

1. WHEN command 'F' is received, THE Motor_Driver SHALL drive the robot forward
2. WHEN command 'B' is received, THE Motor_Driver SHALL drive the robot backward
3. WHEN command 'L' is received, THE Motor_Driver SHALL turn the robot left
4. WHEN command 'R' is received, THE Motor_Driver SHALL turn the robot right
5. WHEN command 'S' is received, THE Motor_Driver SHALL stop all motor movement
6. THE Motor_Driver SHALL maintain the last commanded movement state until a new command is received
7. THE Robot_System SHALL execute movement commands only in Manual_Mode

### Requirement 6: Water Pump Control

**User Story:** As a robot operator, I want to toggle the water pump on and off, so that I can control when water is sprayed.

#### Acceptance Criteria

1. WHEN command 'W' is received, THE Pump_Relay SHALL toggle between on and off states
2. THE Pump_Relay SHALL initialize to the off state at startup
3. WHEN the Pump_Relay is on, THE Robot_System SHALL supply power to the water pump
4. WHEN the Pump_Relay is off, THE Robot_System SHALL cut power to the water pump

### Requirement 7: App-Controlled Autonomous Mode

**User Story:** As a robot operator, I want to switch between manual and autonomous modes via the mobile app, so that I can choose between direct control and automatic fire-fighting.

#### Acceptance Criteria

1. THE Robot_System SHALL support two operating modes: Manual_Mode and Autonomous_Mode
2. THE Robot_System SHALL initialize in Manual_Mode at startup
3. WHEN command 'M' is received via UDP, THE Robot_System SHALL switch to Manual_Mode
4. WHEN command 'A' is received via UDP, THE Robot_System SHALL switch to Autonomous_Mode
5. WHILE in Manual_Mode, THE Robot_System SHALL respond to movement and servo commands from the Mobile_App
6. WHILE in Autonomous_Mode, THE Robot_System SHALL ignore movement commands from the Mobile_App
7. WHILE in Autonomous_Mode, THE Robot_System SHALL execute the autonomous fire-fighting algorithm

### Requirement 8: Autonomous Fire Detection

**User Story:** As a robot operator, I want the robot to automatically detect fires using its sensors, so that it can locate fire sources without manual guidance.

#### Acceptance Criteria

1. WHILE in Autonomous_Mode, THE Robot_System SHALL continuously read all three Flame_Sensor_Array sensors
2. WHEN any sensor reads below the fire detection threshold (700), THE Robot_System SHALL identify fire presence
3. WHEN multiple sensors detect fire, THE Robot_System SHALL determine the fire direction based on the sensor with the lowest reading
4. IF the left sensor has the lowest reading, THEN THE Robot_System SHALL classify fire direction as left
5. IF the center sensor has the lowest reading, THEN THE Robot_System SHALL classify fire direction as center
6. IF the right sensor has the lowest reading, THEN THE Robot_System SHALL classify fire direction as right

### Requirement 9: Autonomous Fire Approach

**User Story:** As a robot operator, I want the robot to automatically move toward detected fires, so that it can position itself for effective fire suppression.

#### Acceptance Criteria

1. WHILE in Autonomous_Mode, WHEN fire is detected in the center direction, THE Robot_System SHALL move forward toward the fire
2. WHILE in Autonomous_Mode, WHEN fire is detected in the left direction, THE Robot_System SHALL turn left for 500 milliseconds
3. WHILE in Autonomous_Mode, WHEN fire is detected in the right direction, THE Robot_System SHALL turn right for 500 milliseconds
4. WHEN the center sensor reading drops below the approach threshold (35), THE Robot_System SHALL stop forward movement
5. WHEN no fire is detected, THE Robot_System SHALL stop all movement

### Requirement 10: Autonomous Fire Suppression

**User Story:** As a robot operator, I want the robot to automatically spray water when close to a fire, so that it can extinguish fires without manual intervention.

#### Acceptance Criteria

1. WHILE in Autonomous_Mode, WHEN the center sensor reading is below the approach threshold (35), THE Robot_System SHALL activate the Pump_Relay
2. WHILE the Pump_Relay is active in Autonomous_Mode, THE Robot_System SHALL execute a sweep pattern with the Pan_Servo
3. THE sweep pattern SHALL move the Pan_Servo to left position, wait 1 second, move to center, wait 1 second, move to right, wait 1 second, then return to center
4. WHEN the center sensor reading rises above the fire detection threshold (700), THE Robot_System SHALL deactivate the Pump_Relay
5. WHEN the Pump_Relay is deactivated, THE Robot_System SHALL stop the servo sweep pattern

### Requirement 11: Single-File Implementation

**User Story:** As a developer, I want all robot code in a single file, so that the codebase remains simple and easy to maintain.

#### Acceptance Criteria

1. THE Robot_System SHALL implement all functionality in a single main.cpp file
2. THE Robot_System SHALL NOT use separate header files for robot logic
3. THE Robot_System SHALL NOT use FreeRTOS tasks or multi-threading
4. THE Robot_System SHALL use a sequential loop-based architecture

### Requirement 12: Configuration Management

**User Story:** As a developer, I want configurable parameters clearly defined, so that I can easily adjust robot behavior without modifying logic code.

#### Acceptance Criteria

1. THE Robot_System SHALL define all pin assignments in a clearly marked configuration section at the top of main.cpp
2. THE Robot_System SHALL define WiFi credentials (SSID and password) as configurable #define constants at the top of main.cpp
3. THE Robot_System SHALL define servo angle positions (pan left, pan center, pan right, tilt up, tilt center, tilt down) as configurable constants
4. THE Robot_System SHALL define flame sensor thresholds (detection threshold and approach threshold) as configurable constants
5. THE Robot_System SHALL define timing values (turn duration, sweep delays) as configurable constants
6. ALL configurable parameters SHALL be grouped in a USER CONFIGURABLE SECTION at the beginning of the file

### Requirement 13: Mobile App Command Compatibility

**User Story:** As a mobile app developer, I want to reuse existing command characters where possible, so that I minimize changes to the Flutter application.

#### Acceptance Criteria

1. THE Command_Protocol SHALL use 'F', 'B', 'L', 'R', 'S' for movement commands (unchanged from Bluetooth version)
2. THE Command_Protocol SHALL use 'W' for water pump toggle (unchanged from Bluetooth version)
3. THE Command_Protocol SHALL use 'Z', 'X' for pan servo control (left/right respectively)
4. THE Command_Protocol SHALL use 'V', 'C' for tilt servo control (down/up respectively)
5. THE Command_Protocol SHALL use 'M' for Manual mode and 'A' for Autonomous mode
6. THE Robot_System SHALL NOT use the legacy commands '0'-'9', 'I', 'G' from the Bluetooth version

### Requirement 14: PlatformIO Configuration

**User Story:** As a developer, I want proper PlatformIO configuration for ESP32, so that the project builds correctly with all required libraries.

#### Acceptance Criteria

1. THE platformio.ini file SHALL specify the ESP32 platform
2. THE platformio.ini file SHALL specify an appropriate ESP32 board (e.g., esp32dev)
3. THE platformio.ini file SHALL specify the Arduino framework
4. THE platformio.ini file SHALL include the Servo library dependency compatible with ESP32
5. THE platformio.ini file SHALL NOT include SoftwareSerial library (not needed for ESP32)

### Requirement 15: Initialization and Startup

**User Story:** As a robot operator, I want the robot to initialize safely and predictably, so that it starts in a known safe state.

#### Acceptance Criteria

1. WHEN the ESP32_Controller powers on, THE Robot_System SHALL initialize all GPIO pins before use
2. THE Motor_Driver SHALL be set to stopped state during initialization
3. THE Pump_Relay SHALL be set to off state during initialization
4. THE Pan_Servo SHALL be set to center position during initialization
5. THE Tilt_Servo SHALL be set to center position during initialization
6. THE WiFi_Module SHALL establish the Access_Point before entering the main loop
7. THE UDP_Server SHALL begin listening before entering the main loop
8. THE Robot_System SHALL enter Manual_Mode after initialization completes

