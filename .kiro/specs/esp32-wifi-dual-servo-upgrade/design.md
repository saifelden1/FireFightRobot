# Design Document: ESP32 WiFi Dual-Servo Upgrade

## Overview

This design document specifies the architecture and implementation approach for migrating a fire-fighting robot from Arduino Uno with Bluetooth communication to ESP32 with WiFi communication and dual-axis water pump control.

### Migration Summary

**From (Arduino Uno):**
- Bluetooth communication via SoftwareSerial
- Single servo for horizontal water pump control
- Physical mode switch (digital pin)
- 10 discrete servo angle commands (0-9)

**To (ESP32):**
- WiFi Access Point with UDP server
- Dual servos for pan/tilt water pump control
- App-controlled mode switching (M/A commands)
- Simplified servo commands (Z/X for pan, V/C for tilt)

### Key Design Principles

1. **Single-file architecture** - All code in `main.cpp` with no separate headers
2. **Sequential execution** - No FreeRTOS tasks, simple loop-based design
3. **Configuration-first** - All tunable parameters in a clearly marked section
4. **Backward compatibility** - Preserve core movement and pump commands (F/B/L/R/S/W)
5. **Hardware abstraction** - Helper functions isolate hardware-specific operations

## Architecture

### System Architecture Diagram

```mermaid
graph TB
    subgraph "Mobile App (Flutter)"
        A[User Interface]
        B[UDP Client]
    end
    
    subgraph "ESP32 Controller"
        C[WiFi Access Point<br/>192.168.4.1]
        D[UDP Server<br/>Port 8888]
        E[Command Parser]
        F[Mode Manager]
        G[Manual Mode Handler]
        H[Autonomous Mode Handler]
    end
    
    subgraph "Hardware Layer"
        I[Motor Driver<br/>IN1-IN4]
        J[Flame Sensors<br/>L/C/R ADC]
        K[Pump Relay]
        L[Pan Servo<br/>PWM]
        M[Tilt Servo<br/>PWM]
    end
    
    A --> B
    B -->|UDP Packets| C
    C --> D
    D --> E
    E --> F
    F -->|Manual Mode| G
    F -->|Autonomous Mode| H
    G --> I
    G --> K
    G --> L
    G --> M
    H --> I
    H --> J
    H --> K
    H --> L
```

### Execution Flow

```mermaid
stateDiagram-v2
    [*] --> Setup
    Setup --> InitializeHardware
    InitializeHardware --> StartWiFiAP
    StartWiFiAP --> StartUDPServer
    StartUDPServer --> ManualMode
    
    ManualMode --> CheckUDP: loop()
    CheckUDP --> ParseCommand: Packet received
    ParseCommand --> ExecuteManual: Valid command
    ExecuteManual --> ManualMode
    CheckUDP --> ManualMode: No packet
    
    ManualMode --> AutonomousMode: 'A' command
    AutonomousMode --> ReadSensors: loop()
    ReadSensors --> DetectFire: Analyze readings
    DetectFire --> Navigate: Fire detected
    Navigate --> Approach: Center fire
    Approach --> Suppress: Close enough
    Suppress --> ReadSensors: Continue
    DetectFire --> ReadSensors: No fire
    
    AutonomousMode --> ManualMode: 'M' command
```

## Components and Interfaces

### 1. WiFi Access Point Module

**Responsibility:** Create and maintain WiFi hotspot for mobile app connection.

**Configuration:**
```cpp
#define WIFI_SSID "FireFighter_Robot"
#define WIFI_PASSWORD "robot12345"
#define WIFI_IP "192.168.4.1"
```

**Interface:**
```cpp
void setupWiFiAP();
// Initializes WiFi in Access Point mode
// Sets static IP to 192.168.4.1
// Configures WPA2 security with password
```

**Implementation Notes:**
- Uses ESP32's built-in WiFi library (`WiFi.h`)
- Configured in `setup()` before main loop
- Remains active throughout robot operation
- No reconnection logic needed (AP mode is persistent)

### 2. UDP Server Module

**Responsibility:** Listen for and receive command packets from mobile app.

**Configuration:**
```cpp
#define UDP_PORT 8888
```

**Interface:**
```cpp
void setupUDPServer();
// Initializes UDP socket on port 8888
// Binds to all interfaces

char receiveUDPCommand();
// Non-blocking check for UDP packets
// Returns command character or '\0' if no packet
// Processes single-character commands only
```

**Implementation Notes:**
- Uses `WiFiUDP` library
- Non-blocking `parsePacket()` check in main loop
- Ignores packets with length != 1
- No response packets sent (one-way communication)

### 3. Command Parser

**Responsibility:** Validate and route commands to appropriate handlers.

**Command Protocol:**

| Command | Category | Action | Mode |
|---------|----------|--------|------|
| F | Movement | Forward | Manual |
| B | Movement | Backward | Manual |
| L | Movement | Left turn | Manual |
| R | Movement | Right turn | Manual |
| S | Movement | Stop | Manual |
| W | Pump | Toggle on/off | Manual |
| Z | Pan Servo | Left (25°) | Manual |
| X | Pan Servo | Right (130°) | Manual |
| V | Tilt Servo | Down (configurable) | Manual |
| C | Tilt Servo | Up (configurable) | Manual |
| M | Mode | Switch to Manual | Both |
| A | Mode | Switch to Autonomous | Both |

**Interface:**
```cpp
void parseAndExecuteCommand(char cmd);
// Routes command to appropriate handler based on current mode
// Ignores invalid commands silently
```

### 4. Mode Manager

**Responsibility:** Track and switch between Manual and Autonomous modes.

**State:**
```cpp
bool manualMode = true;  // true = manual, false = autonomous
```

**Interface:**
```cpp
void setManualMode();
// Switches to manual mode
// Stops any autonomous actions in progress

void setAutonomousMode();
// Switches to autonomous mode
// Initializes autonomous state machine
```

**Mode Transition Rules:**
- System starts in Manual mode
- Mode can be changed at any time via M/A commands
- Switching to Manual immediately stops autonomous navigation
- Switching to Autonomous ignores manual movement commands

### 5. Motor Driver Controller

**Responsibility:** Control robot movement via H-bridge motor driver.

**Pin Configuration:**
```cpp
#define MOTOR_IN1 25  // Left motor forward
#define MOTOR_IN2 26  // Left motor backward
#define MOTOR_IN3 27  // Right motor forward
#define MOTOR_IN4 14  // Right motor backward
```

**Interface:**
```cpp
void stopMotors();
void moveForward();
void moveBackward();
void turnLeft();
void turnRight();
```

**Implementation Notes:**
- Uses GPIO digital output (HIGH/LOW)
- Pin assignments chosen to avoid boot-mode pins (GPIO 0, 2, 15)
- Motor direction may need inversion based on wiring
- No PWM speed control (full speed only)

### 6. Flame Sensor Array

**Responsibility:** Read analog flame sensor values for fire detection.

**Pin Configuration:**
```cpp
#define FLAME_LEFT_PIN   34   // ADC1_CH6
#define FLAME_CENTER_PIN 35   // ADC1_CH7
#define FLAME_RIGHT_PIN  32   // ADC1_CH4
```

**Thresholds:**
```cpp
#define FIRE_DETECTION_THRESHOLD 700  // Above = no fire
#define FIRE_APPROACH_THRESHOLD 35    // Below = very close
```

**Interface:**
```cpp
struct FlameReadings {
    int left;
    int center;
    int right;
};

FlameReadings readFlameS sensors();
// Returns current analog readings from all three sensors
// Lower values indicate stronger fire detection

FireDirection analyzeFireDirection(FlameReadings readings);
// Returns: FIRE_LEFT, FIRE_CENTER, FIRE_RIGHT, or NO_FIRE
// Based on lowest sensor reading below threshold
```

**Implementation Notes:**
- ESP32 ADC reads 0-4095 (12-bit)
- Sensors are active-low (lower value = more fire)
- Uses ADC1 pins to avoid WiFi conflicts (ADC2 unavailable with WiFi)
- Thresholds may need calibration based on sensor model

### 7. Pump Relay Controller

**Responsibility:** Control water pump on/off state.

**Pin Configuration:**
```cpp
#define PUMP_RELAY_PIN 13
```

**State:**
```cpp
bool pumpState = false;  // false = off, true = on
```

**Interface:**
```cpp
void pumpOn();
void pumpOff();
void togglePump();  // For manual 'W' command
```

**Implementation Notes:**
- Relay module may be active-LOW or active-HIGH
- Configuration assumes active-LOW (LOW = pump on)
- Pump initializes to OFF state at startup

### 8. Dual Servo Controller

**Responsibility:** Control pan and tilt servos for water pump aiming.

**Pin Configuration:**
```cpp
#define PAN_SERVO_PIN  18   // PWM-capable
#define TILT_SERVO_PIN 19   // PWM-capable
```

**Angle Configuration:**
```cpp
// Pan servo (horizontal)
#define PAN_LEFT_ANGLE   25
#define PAN_CENTER_ANGLE 90
#define PAN_RIGHT_ANGLE  130

// Tilt servo (vertical)
#define TILT_DOWN_ANGLE  60   // User-configurable
#define TILT_CENTER_ANGLE 90
#define TILT_UP_ANGLE    120  // User-configurable
```

**Interface:**
```cpp
void initializeServos();
// Attaches servos to pins
// Sets both to center position

void setPanServo(int angle);
void setTiltServo(int angle);

void panLeft();    // Move to PAN_LEFT_ANGLE
void panCenter();  // Move to PAN_CENTER_ANGLE
void panRight();   // Move to PAN_RIGHT_ANGLE

void tiltDown();   // Move to TILT_DOWN_ANGLE
void tiltCenter(); // Move to TILT_CENTER_ANGLE
void tiltUp();     // Move to TILT_UP_ANGLE
```

**Implementation Notes:**
- Uses ESP32-compatible Servo library
- Servos maintain last position (no continuous refresh needed)
- Angle ranges: 0-180 degrees
- Pins chosen for stable PWM output

### 9. Manual Mode Handler

**Responsibility:** Execute commands received from mobile app.

**Interface:**
```cpp
void handleManualMode();
// Called in main loop when manualMode == true
// Checks for UDP commands and executes them
// Handles: F, B, L, R, S, W, Z, X, V, C
```

**Command Execution:**
- Movement commands (F/B/L/R/S) → Motor driver
- Pump command (W) → Toggle pump relay
- Pan commands (Z/X) → Pan servo
- Tilt commands (V/C) → Tilt servo
- Commands execute immediately (no queuing)

### 10. Autonomous Mode Handler

**Responsibility:** Implement fire detection and suppression algorithm.

**State Machine:**
```cpp
enum AutonomousState {
    SEARCHING,    // No fire detected, stationary
    NAVIGATING,   // Fire detected, moving toward it
    SUPPRESSING   // Close to fire, spraying water
};
```

**Interface:**
```cpp
void handleAutonomousMode();
// Called in main loop when manualMode == false
// Implements fire-fighting state machine
```

**Algorithm:**

1. **Fire Detection Phase:**
   - Read all three flame sensors
   - If any sensor < FIRE_DETECTION_THRESHOLD → fire detected
   - Determine direction from lowest sensor reading

2. **Navigation Phase:**
   - If fire is LEFT → turn left for 500ms, stop
   - If fire is RIGHT → turn right for 500ms, stop
   - If fire is CENTER → move forward until sensor < FIRE_APPROACH_THRESHOLD

3. **Suppression Phase:**
   - When center sensor < FIRE_APPROACH_THRESHOLD:
     - Stop motors
     - Turn pump ON
     - Execute sweep pattern:
       - Pan left → wait 1s
       - Pan center → wait 1s
       - Pan right → wait 1s
       - Pan center → wait 1s
     - Repeat sweep while sensor < FIRE_DETECTION_THRESHOLD
   - When sensor > FIRE_DETECTION_THRESHOLD:
     - Turn pump OFF
     - Return to detection phase

## Data Models

### Configuration Structure

All user-configurable parameters grouped at top of `main.cpp`:

```cpp
// ================= USER CONFIGURABLE SECTION =================

// WiFi Configuration
#define WIFI_SSID "FireFighter_Robot"
#define WIFI_PASSWORD "robot12345"

// Pin Assignments
#define MOTOR_IN1 25
#define MOTOR_IN2 26
#define MOTOR_IN3 27
#define MOTOR_IN4 14
#define PUMP_RELAY_PIN 13
#define PAN_SERVO_PIN 18
#define TILT_SERVO_PIN 19
#define FLAME_LEFT_PIN 34
#define FLAME_CENTER_PIN 35
#define FLAME_RIGHT_PIN 32

// Servo Angles
#define PAN_LEFT_ANGLE 25
#define PAN_CENTER_ANGLE 90
#define PAN_RIGHT_ANGLE 130
#define TILT_DOWN_ANGLE 60
#define TILT_CENTER_ANGLE 90
#define TILT_UP_ANGLE 120

// Flame Sensor Thresholds
#define FIRE_DETECTION_THRESHOLD 700
#define FIRE_APPROACH_THRESHOLD 35

// Timing Constants
#define TURN_DURATION_MS 500
#define SWEEP_DELAY_MS 1000

// ============================================================
```

### Runtime State

```cpp
// Global state variables
bool manualMode = true;
bool pumpState = false;
WiFiUDP udpServer;
Servo panServo;
Servo tiltServo;
```

### Command Protocol Data

```cpp
// Command definitions
const char CMD_FORWARD = 'F';
const char CMD_BACKWARD = 'B';
const char CMD_LEFT = 'L';
const char CMD_RIGHT = 'R';
const char CMD_STOP = 'S';
const char CMD_PUMP_TOGGLE = 'W';
const char CMD_PAN_LEFT = 'Z';
const char CMD_PAN_RIGHT = 'X';
const char CMD_TILT_DOWN = 'V';
const char CMD_TILT_UP = 'C';
const char CMD_MODE_MANUAL = 'M';
const char CMD_MODE_AUTO = 'A';
```

## Error Handling

### WiFi Connection Failures

**Scenario:** ESP32 fails to create Access Point

**Handling:**
- Log error to Serial monitor
- Retry AP creation up to 3 times
- If all retries fail, enter error state with LED indicator
- Do not proceed to main loop without active AP

**Implementation:**
```cpp
void setupWiFiAP() {
    int retries = 0;
    while (retries < 3) {
        WiFi.softAP(WIFI_SSID, WIFI_PASSWORD);
        WiFi.softAPConfig(IPAddress(192,168,4,1), 
                          IPAddress(192,168,4,1), 
                          IPAddress(255,255,255,0));
        if (WiFi.softAPIP() == IPAddress(192,168,4,1)) {
            Serial.println("WiFi AP started successfully");
            return;
        }
        retries++;
        delay(1000);
    }
    Serial.println("FATAL: WiFi AP failed to start");
    while(1) { delay(1000); }  // Halt execution
}
```

### UDP Server Failures

**Scenario:** UDP socket fails to bind

**Handling:**
- Log error to Serial monitor
- Retry binding up to 3 times
- If all retries fail, enter error state
- Do not proceed without active UDP server

### Invalid Commands

**Scenario:** Received command character not in protocol

**Handling:**
- Silently ignore invalid commands
- No error response sent to client
- Continue normal operation
- Log to Serial for debugging

### Sensor Reading Errors

**Scenario:** Flame sensor returns out-of-range value

**Handling:**
- Treat as "no fire detected" (safe default)
- Log anomaly to Serial
- Continue autonomous operation
- Do not halt robot

### Servo Attachment Failures

**Scenario:** Servo fails to attach to pin

**Handling:**
- Log error to Serial
- Continue operation (servo commands will be no-ops)
- Do not halt robot (movement still functional)

### Motor Driver Failures

**Scenario:** Motor driver not responding

**Detection:** Not detectable in software (hardware issue)

**Mitigation:**
- Ensure proper wiring during setup
- Test motor functions before autonomous mode
- No runtime detection possible

## Testing Strategy

### Unit Testing Approach

Since this is an embedded firmware project with heavy hardware dependencies, property-based testing is **not applicable**. The testing strategy focuses on:

1. **Command Parser Unit Tests**
   - Test valid command recognition
   - Test invalid command rejection
   - Test mode-specific command filtering
   - Framework: Unity or Google Test with mocks

2. **State Machine Logic Tests**
   - Test mode transitions (M ↔ A)
   - Test autonomous state transitions
   - Test fire direction determination logic
   - Mock sensor readings for deterministic tests

3. **Configuration Validation Tests**
   - Test pin assignment conflicts
   - Test angle range validation
   - Test threshold value sanity

### Integration Testing

1. **Hardware-in-the-Loop Tests**
   - Test WiFi AP creation and stability
   - Test UDP packet reception
   - Test servo movement accuracy
   - Test motor driver response
   - Test flame sensor readings

2. **End-to-End Manual Mode Tests**
   - Send each command via UDP
   - Verify correct hardware response
   - Test command latency (<50ms)

3. **End-to-End Autonomous Mode Tests**
   - Simulate fire with flame source
   - Verify detection and navigation
   - Verify suppression sequence
   - Test fire extinguishment detection

### Manual Testing Procedures

1. **WiFi Connectivity Test**
   - Connect mobile device to robot AP
   - Verify IP assignment
   - Test UDP packet delivery

2. **Servo Calibration Test**
   - Send Z, X, V, C commands
   - Measure actual servo angles
   - Adjust angle constants if needed

3. **Flame Sensor Calibration**
   - Read sensors with no fire (ambient)
   - Read sensors at various distances from flame
   - Adjust FIRE_DETECTION_THRESHOLD and FIRE_APPROACH_THRESHOLD

4. **Autonomous Sequence Test**
   - Place robot 2m from fire
   - Switch to autonomous mode
   - Verify: detection → navigation → approach → suppression
   - Verify pump turns off when fire extinguished

### Test Coverage Goals

- **Command parsing:** 100% of valid commands
- **Mode transitions:** All state combinations
- **Autonomous logic:** All fire direction scenarios
- **Error handling:** All defined error scenarios
- **Hardware integration:** All peripherals tested individually and together

### Continuous Testing

- Serial monitor logging for all major events
- Debug mode with verbose sensor readings
- Test harness for automated command sequences
- Regression tests after any code changes

## Implementation Plan

### Phase 1: Hardware Setup and Pin Configuration

**Tasks:**
1. Update `platformio.ini` for ESP32 platform
2. Define all pin assignments in configuration section
3. Implement GPIO initialization in `setup()`
4. Test each peripheral individually (motors, servos, sensors, relay)

**Validation:**
- All pins configured correctly
- No pin conflicts
- Each peripheral responds to test commands

### Phase 2: WiFi and UDP Communication

**Tasks:**
1. Implement `setupWiFiAP()` function
2. Implement `setupUDPServer()` function
3. Implement `receiveUDPCommand()` function
4. Test AP creation and UDP packet reception

**Validation:**
- Mobile device can connect to robot AP
- UDP packets received correctly
- Command characters extracted properly

### Phase 3: Manual Mode Implementation

**Tasks:**
1. Implement motor control helper functions
2. Implement servo control helper functions
3. Implement pump control functions
4. Implement `handleManualMode()` function
5. Test each command from mobile app

**Validation:**
- All movement commands work correctly
- Pump toggles on/off
- Both servos respond to commands
- Mode switching works

### Phase 4: Autonomous Mode Implementation

**Tasks:**
1. Implement `readFlameSensors()` function
2. Implement `analyzeFireDirection()` function
3. Implement autonomous state machine in `handleAutonomousMode()`
4. Implement sweep pattern function
5. Test with real fire source

**Validation:**
- Fire detection works at expected distances
- Robot navigates toward fire correctly
- Suppression sequence executes properly
- Robot stops when fire extinguished

### Phase 5: Integration and Testing

**Tasks:**
1. Perform full end-to-end tests
2. Calibrate sensor thresholds
3. Tune servo angles
4. Adjust timing constants
5. Stress test WiFi stability

**Validation:**
- Complete fire-fighting mission successful
- No crashes or hangs
- WiFi remains stable
- All commands responsive

### Phase 6: Documentation and Deployment

**Tasks:**
1. Document final pin assignments
2. Document calibrated threshold values
3. Create user manual for mobile app
4. Create troubleshooting guide

**Deliverables:**
- Fully functional ESP32 firmware
- Updated mobile app (if needed)
- Configuration guide
- User manual

## Migration Notes

### Code Changes from Arduino Uno

1. **Remove SoftwareSerial:**
   - Delete `#include <SoftwareSerial.h>`
   - Delete `SoftwareSerial BTSerial(RX, TX);`
   - Replace with WiFiUDP

2. **Remove Mode Switch Pin:**
   - Delete `MODE_SWITCH_PIN` definition
   - Delete `digitalRead(MODE_SWITCH_PIN)` logic
   - Replace with command-based mode switching

3. **Add Second Servo:**
   - Add `Servo tiltServo;` declaration
   - Add tilt servo pin and angles
   - Add tilt control functions

4. **Simplify Servo Commands:**
   - Remove 10 discrete angle commands (0-9)
   - Remove `CMD_START_FIGHT` and `CMD_STOP_FIGHT`
   - Add Z/X for pan, V/C for tilt

5. **Update Pin Assignments:**
   - Change all pin numbers to ESP32-compatible GPIO
   - Avoid boot-mode pins (0, 2, 15)
   - Use ADC1 pins for flame sensors

### Mobile App Changes

The Flutter app (`main.dart`) already implements:
- UDP communication to 192.168.4.1:8888 ✓
- Commands F, B, L, R, S, W ✓
- Joystick controls ✓

**Required app changes:**
- Update arm joystick to send Z/X/V/C instead of 0-9
- Add mode toggle button (M/A commands)
- Remove "start fight" button (I command)
- Update connection status to show WiFi instead of Bluetooth

### Backward Compatibility

**Preserved:**
- Movement commands (F, B, L, R, S)
- Pump toggle (W)
- Joystick control paradigm

**Changed:**
- Communication protocol (Bluetooth → WiFi/UDP)
- Mode switching (physical switch → app command)
- Servo control (10 angles → 4 directions)

**Removed:**
- Manual fight sequence (I/G commands)
- Discrete servo angles (0-9 commands)

## Appendix: ESP32 Pin Reference

### Recommended Pin Assignments

| Function | Pin | Notes |
|----------|-----|-------|
| MOTOR_IN1 | GPIO 25 | Safe for output |
| MOTOR_IN2 | GPIO 26 | Safe for output |
| MOTOR_IN3 | GPIO 27 | Safe for output |
| MOTOR_IN4 | GPIO 14 | Safe for output |
| PUMP_RELAY | GPIO 13 | Safe for output |
| PAN_SERVO | GPIO 18 | PWM-capable |
| TILT_SERVO | GPIO 19 | PWM-capable |
| FLAME_LEFT | GPIO 34 | ADC1_CH6, input only |
| FLAME_CENTER | GPIO 35 | ADC1_CH7, input only |
| FLAME_RIGHT | GPIO 32 | ADC1_CH4 |

### Pins to Avoid

- **GPIO 0:** Boot mode selection (must be HIGH at boot)
- **GPIO 2:** Boot mode selection, onboard LED
- **GPIO 15:** Boot mode selection (must be LOW at boot)
- **GPIO 6-11:** Connected to flash memory
- **GPIO 36-39:** Input only, no pullup/pulldown
- **ADC2 pins (GPIO 0, 2, 4, 12-15, 25-27):** Unavailable when WiFi active

### ADC Characteristics

- **Resolution:** 12-bit (0-4095)
- **Voltage range:** 0-3.3V (with attenuation)
- **ADC1:** Can be used with WiFi
- **ADC2:** Cannot be used with WiFi (conflict)

### PWM Characteristics

- **Channels:** 16 independent PWM channels
- **Resolution:** Up to 16-bit
- **Frequency:** Configurable (50Hz for servos)
- **Servo library:** Handles PWM configuration automatically
