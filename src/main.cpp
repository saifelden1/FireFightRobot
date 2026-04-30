/****************************/
/* FireFighter Robot Code */
/* ESP32 WiFi Dual-Servo Upgrade */
/* Date: 2024-05-15 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <Servo.h>


// ================= USER CONFIGURABLE SECTION =================

// ---------------- WiFi Configuration ----------------
#define WIFI_SSID "FireFighter_Robot"
#define WIFI_PASSWORD "robot12345"
#define UDP_PORT 8888

// ---------------- Motor Driver Pins (ESP32) ----------------
#define MOTOR_IN1 25  // Left motor forward
#define MOTOR_IN2 26  // Left motor backward
#define MOTOR_IN3 27  // Right motor forward
#define MOTOR_IN4 14  // Right motor backward

// ---------------- Pump Relay Pin ----------------
#define PUMP_RELAY_PIN 13

// ---------------- Servo Pins (PWM-capable) ----------------
#define PAN_SERVO_PIN 18   // Horizontal servo (left/right)
#define TILT_SERVO_PIN 19  // Vertical servo (up/down)

// ---------------- Flame Sensor Pins (ADC1 for WiFi compatibility) ----------------
#define FLAME_LEFT_PIN 34    // ADC1_CH6 (input only)
#define FLAME_CENTER_PIN 35  // ADC1_CH7 (input only)
#define FLAME_RIGHT_PIN 32   // ADC1_CH4

// ---------------- Servo Angle Constants ----------------
// Pan servo (horizontal)
#define PAN_LEFT_ANGLE 25
#define PAN_CENTER_ANGLE 90
#define PAN_RIGHT_ANGLE 130

// Tilt servo (vertical)
#define TILT_DOWN_ANGLE 60
#define TILT_CENTER_ANGLE 90
#define TILT_UP_ANGLE 120

// ---------------- Flame Sensor Thresholds ----------------
#define FIRE_DETECTION_THRESHOLD 700  // Above this value = no fire
#define FIRE_APPROACH_THRESHOLD 35    // Below this value = very close to fire

// ---------------- Timing Constants ----------------
#define TURN_DURATION_MS 500   // Duration for turn maneuvers (milliseconds)
#define SWEEP_DELAY_MS 1000    // Delay between servo sweep positions (milliseconds)

// ---------------- Command Protocol Constants ----------------
// Movement commands
const char CMD_FORWARD = 'F';
const char CMD_BACKWARD = 'B';
const char CMD_LEFT = 'L';
const char CMD_RIGHT = 'R';
const char CMD_STOP = 'S';

// Pump control
const char CMD_PUMP_TOGGLE = 'W';

// Pan servo commands (horizontal)
const char CMD_PAN_LEFT = 'Z';
const char CMD_PAN_RIGHT = 'X';

// Tilt servo commands (vertical)
const char CMD_TILT_DOWN = 'V';
const char CMD_TILT_UP = 'C';

// Mode switching commands
const char CMD_MODE_MANUAL = 'M';
const char CMD_MODE_AUTO = 'A';

// ============================================================

// ================= GLOBAL STATE VARIABLES =================
WiFiUDP udpServer;           // UDP server for receiving commands
Servo panServo;              // Pan servo (horizontal control)
Servo tiltServo;             // Tilt servo (vertical control)
bool manualMode = true;      // true = manual mode, false = autonomous mode
bool pumpState = false;      // false = pump off, true = pump on

// =========================================================

// ================= FLAME SENSOR DATA STRUCTURES =================

// Structure to hold flame sensor readings
struct FlameReadings 
{
  int left;
  int center;
  int right;
};

// Enum for fire direction determination
enum FireDirection 
{
  NO_FIRE,
  FIRE_LEFT,
  FIRE_CENTER,
  FIRE_RIGHT
};

// =========================================================

// ================= WIFI ACCESS POINT SETUP =================
void setupWiFiAP() 
{
  Serial.println("Starting WiFi Access Point...");
  WiFi.mode(WIFI_AP);
  
  for (int attempt = 1; attempt <= 3; attempt++) 
  {
    WiFi.softAP(WIFI_SSID, WIFI_PASSWORD);
    WiFi.softAPConfig(IPAddress(192,168,4,1), IPAddress(192,168,4,1), IPAddress(255,255,255,0));
    delay(500);
    
    if (WiFi.softAPIP() == IPAddress(192,168,4,1)) 
    {
      Serial.println("WiFi AP started!");
      Serial.print("SSID: ");
      Serial.println(WIFI_SSID);
      Serial.print("IP: ");
      Serial.println(WiFi.softAPIP());
      return;
    }
    
    Serial.print("Attempt ");
    Serial.print(attempt);
    Serial.println(" failed, retrying...");
    delay(1000);
  }
  
  Serial.println("FATAL: WiFi failed! Restarting...");
  delay(3000);
  ESP.restart();
}

// =========================================================

// ================= UDP SERVER SETUP =================
void setupUDPServer() 
{
  Serial.println("Initializing UDP server...");
  
  int retries = 0;
  const int maxRetries = 3;
  
  while (retries < maxRetries) 
  {
    if (udpServer.begin(UDP_PORT)) 
    {
      Serial.println("UDP server started successfully!");
      Serial.print("Listening on port: ");
      Serial.println(UDP_PORT);
      return;  // Success!
    }
    
    // Retry logic
    retries++;
    Serial.print("UDP server start failed. Retry ");
    Serial.print(retries);
    Serial.print("/");
    Serial.println(maxRetries);
    delay(1000);
  }
  
  // All retries failed - restart the device
  Serial.println("FATAL ERROR: UDP server failed to start after all retries!");
  Serial.println("Restarting device in 3 seconds...");
  delay(3000);
  ESP.restart();  // Automatic software reset instead of infinite loop
}

// =========================================================

// ================= UDP COMMAND RECEPTION =================
char receiveUDPCommand() 
{
  // Non-blocking check for UDP packets
  int packetSize = udpServer.parsePacket();
  
  if (packetSize == 0) 
  {
    // No packet available
    return '\0';
  }
  
  // Check if packet length is exactly 1 (single character command)
  if (packetSize != 1) 
  {
    // Invalid packet length - ignore it
    // Note: parsePacket() automatically discards unread data on next call
    return '\0';
  }
  
  // Read the single character command
  char command = udpServer.read();
  
  return command;
}

// =========================================================


// ================= MOTOR CONTROL FUNCTIONS =================

// Stop all motors - set all IN pins LOW
void stopMotors() 
{
  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);
  digitalWrite(MOTOR_IN3, LOW);
  digitalWrite(MOTOR_IN4, LOW);
}

// Move forward - IN1=HIGH, IN2=LOW, IN3=HIGH, IN4=LOW
void moveForward() 
{
  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);
  digitalWrite(MOTOR_IN3, HIGH);
  digitalWrite(MOTOR_IN4, LOW);
}

// Move backward - IN1=LOW, IN2=HIGH, IN3=LOW, IN4=HIGH
void moveBackward() 
{
  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, HIGH);
  digitalWrite(MOTOR_IN3, LOW);
  digitalWrite(MOTOR_IN4, HIGH);
}

// Turn left - IN1=LOW, IN2=HIGH, IN3=HIGH, IN4=LOW
void turnLeft() 
{
  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, HIGH);
  digitalWrite(MOTOR_IN3, HIGH);
  digitalWrite(MOTOR_IN4, LOW);
}

// Turn right - IN1=HIGH, IN2=LOW, IN3=LOW, IN4=HIGH
void turnRight() 
{
  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);
  digitalWrite(MOTOR_IN3, LOW);
  digitalWrite(MOTOR_IN4, HIGH);
}

// =========================================================

// ================= PUMP RELAY CONTROL FUNCTIONS =================

// Turn pump on - set relay pin LOW (assuming active-LOW relay)
void pumpOn() 
{
  digitalWrite(PUMP_RELAY_PIN, LOW);
  pumpState = true;
}

// Turn pump off - set relay pin HIGH
void pumpOff() 
{
  digitalWrite(PUMP_RELAY_PIN, HIGH);
  pumpState = false;
}

// Toggle pump state - switch between on and off
void togglePump() 
{
  if (pumpState) 
  {
    pumpOff();
  } 
  else 
  {
    pumpOn();
  }
}

// =========================================================

// ================= DUAL SERVO CONTROL FUNCTIONS =================

// Initialize both servos - attach to pins and set to center position
void initializeServos() 
{
  panServo.attach(PAN_SERVO_PIN);
  tiltServo.attach(TILT_SERVO_PIN);
  
  // Set both servos to center position (90 degrees)
  panServo.write(PAN_CENTER_ANGLE);
  tiltServo.write(TILT_CENTER_ANGLE);
  
  delay(500);  // Give servos time to reach position
}

// Set pan servo to specific angle
void setPanServo(int angle) 
{
  panServo.write(angle);
}

// Set tilt servo to specific angle
void setTiltServo(int angle) 
{
  tiltServo.write(angle);
}

// Pan servo control - move to left position
void panLeft() 
{
  setPanServo(PAN_LEFT_ANGLE);
}

// Pan servo control - move to center position
void panCenter() 
{
  setPanServo(PAN_CENTER_ANGLE);
}

// Pan servo control - move to right position
void panRight() 
{
  setPanServo(PAN_RIGHT_ANGLE);
}

// Tilt servo control - move to down position
void tiltDown() 
{
  setTiltServo(TILT_DOWN_ANGLE);
}

// Tilt servo control - move to center position
void tiltCenter() 
{
  setTiltServo(TILT_CENTER_ANGLE);
}

// Tilt servo control - move to up position
void tiltUp() 
{
  setTiltServo(TILT_UP_ANGLE);
}

// =========================================================

// ================= FLAME SENSOR READING FUNCTIONS =================

// Read all three flame sensors and return readings
FlameReadings readFlameSensors() 
{
  FlameReadings readings;
  
  readings.left = analogRead(FLAME_LEFT_PIN);
  readings.center = analogRead(FLAME_CENTER_PIN);
  readings.right = analogRead(FLAME_RIGHT_PIN);
  
  return readings;
}

// Analyze flame sensor readings to determine fire direction
FireDirection analyzeFireDirection(FlameReadings readings) 
{
  // Check if any sensor detects fire (below threshold)
  if (readings.left >= FIRE_DETECTION_THRESHOLD && 
      readings.center >= FIRE_DETECTION_THRESHOLD && 
      readings.right >= FIRE_DETECTION_THRESHOLD) 
  {
    // No fire detected
    return NO_FIRE;
  }
  
  // Find the sensor with the lowest reading (strongest fire signal)
  int lowestReading = readings.left;
  FireDirection direction = FIRE_LEFT;
  
  if (readings.center < lowestReading) 
  {
    lowestReading = readings.center;
    direction = FIRE_CENTER;
  }
  
  if (readings.right < lowestReading) 
  {
    lowestReading = readings.right;
    direction = FIRE_RIGHT;
  }
  
  return direction;
}

// =========================================================

// ================= AUTONOMOUS NAVIGATION FUNCTION =================

// Navigate toward detected fire based on direction
void navigateTowardFire(FireDirection direction) 
{
  switch (direction) 
  {
    case FIRE_CENTER:
      // Move forward while fire is detected but not too close
      while (true) 
      {
        int centerReading = analogRead(FLAME_CENTER_PIN);
        
        // If fire is no longer detected (reading above threshold), stop
        if (centerReading >= FIRE_DETECTION_THRESHOLD) 
        {
          stopMotors();
          break;
        }
        
        // If fire is very close (below approach threshold), stop
        if (centerReading <= FIRE_APPROACH_THRESHOLD) 
        {
          stopMotors();
          break;
        }
        
        // Fire is in detection range, keep moving forward
        moveForward();
      }
      break;
      
    case FIRE_LEFT:
      // Turn left for configured duration
      turnLeft();
      delay(TURN_DURATION_MS);
      stopMotors();
      break;
      
    case FIRE_RIGHT:
      // Turn right for configured duration
      turnRight();
      delay(TURN_DURATION_MS);
      stopMotors();
      break;
      
    case NO_FIRE:
      // No fire detected, stop motors
      stopMotors();
      break;
      
    default:
      // Unknown direction, stop for safety
      stopMotors();
      break;
  }
}

// =========================================================

// ================= AUTONOMOUS FIRE SUPPRESSION FUNCTIONS =================

// Execute servo sweep pattern for water spray coverage
void servoSweepPattern() 
{
  // Move to left position and wait
  panLeft();
  delay(SWEEP_DELAY_MS);
  
  // Move to center position and wait
  panCenter();
  delay(SWEEP_DELAY_MS);
  
  // Move to right position and wait
  panRight();
  delay(SWEEP_DELAY_MS);
  
  // Return to center position and wait
  panCenter();
  delay(SWEEP_DELAY_MS);
}

// Attempt to suppress fire when robot is close enough
// Returns true if fire was suppressed, false if not close enough
bool suppressFire(FlameReadings readings) 
{
  // Check if robot is close enough to fire (center sensor below approach threshold)
  if (readings.center < FIRE_APPROACH_THRESHOLD) 
  {
    // Close enough - activate pump and begin suppression
    pumpOn();
    
    // Continue spraying while fire is still detected
    while (true) 
    {
      // Read current center sensor value
      int centerReading = analogRead(FLAME_CENTER_PIN);
      
      // If fire is extinguished (reading above detection threshold), stop
      if (centerReading >= FIRE_DETECTION_THRESHOLD) 
      {
        break;
      }
      
      // Fire still detected - execute sweep pattern to cover area
      servoSweepPattern();
    }
    
    // Fire suppressed - turn off pump
    pumpOff();
    return true;  // Fire was suppressed
  } 
  else 
  {
    // Not close enough to fire
    return false;
  }
}

// =========================================================

// ================= MODE SWITCHING FUNCTIONS =================

// Switch to manual mode - stops autonomous actions and enables manual control
void setManualMode() 
{
  manualMode = true;
  stopMotors();  // Halt any autonomous movement
  pumpOff();     // Ensure pump is off for safety
  Serial.println("Mode: MANUAL");
}

// Switch to autonomous mode - stops manual actions and enables fire-fighting
void setAutonomousMode() 
{
  manualMode = false;
  stopMotors();  // Clear any manual movement
  Serial.println("Mode: AUTONOMOUS");
}

// =========================================================

// ================= MANUAL MODE HANDLER =================

void handleManualMode() 
{
  // Get command from UDP server (non-blocking)
  char command = receiveUDPCommand();
  
  // If no command received, return immediately
  if (command == '\0') 
  {
    return;
  }
  
  // Process the command
  switch (command) 
  {
    // Movement commands
    case CMD_FORWARD:
      moveForward();
      break;
      
    case CMD_BACKWARD:
      moveBackward();
      break;
      
    case CMD_LEFT:
      turnLeft();
      break;
      
    case CMD_RIGHT:
      turnRight();
      break;
      
    case CMD_STOP:
      stopMotors();
      break;
    
    // Pump control
    case CMD_PUMP_TOGGLE:
      togglePump();
      break;
    
    // Pan servo commands (horizontal)
    case CMD_PAN_LEFT:
      panLeft();
      break;
      
    case CMD_PAN_RIGHT:
      panRight();
      break;
    
    // Tilt servo commands (vertical)
    case CMD_TILT_DOWN:
      tiltDown();
      break;
      
    case CMD_TILT_UP:
      tiltUp();
      break;
    
    // Mode switching commands
    case CMD_MODE_MANUAL:
      setManualMode();
      break;
      
    case CMD_MODE_AUTO:
      setAutonomousMode();
      break;
    
    default:
      // Unknown command - ignore it
      break;
  }
}

// =========================================================

// ================= AUTONOMOUS MODE HANDLER =================

// Handle autonomous fire-fighting mode
void handleAutonomousMode() 
{
  // Read current flame sensor values
  FlameReadings readings = readFlameSensors();
  
  // Analyze fire direction based on sensor readings
  FireDirection fireDirection = analyzeFireDirection(readings);
  
  // Check if fire is detected
  if (fireDirection != NO_FIRE) 
  {
    // Fire detected - navigate toward it
    navigateTowardFire(fireDirection);
    
    // If fire is in center, attempt suppression
    if (fireDirection == FIRE_CENTER) 
    {
      // Read sensors again to check if close enough
      readings = readFlameSensors();
      suppressFire(readings);
    }
  } 
  else 
  {
    // No fire detected - stop motors and ensure pump is off
    stopMotors();
    if (pumpState) 
    {
      pumpOff();
    }
  }
}

// =========================================================








// =========================================================
// =========================================================
// SETUP
void setup() 
{
  // Initialize Serial communication
  Serial.begin(9600);
  delay(100);  // Give serial time to initialize
  Serial.println("\n\n=================================");
  Serial.println("FireFighter Robot - ESP32 WiFi");
  Serial.println("=================================\n");
  
  // Initialize WiFi Access Point
  setupWiFiAP();
  
  // Initialize UDP Server
  setupUDPServer();
  
  // Motor pins
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_IN3, OUTPUT);
  pinMode(MOTOR_IN4, OUTPUT);
  stopMotors();
  
  // Pump relay
  pinMode(PUMP_RELAY_PIN, OUTPUT);
  pumpOff(); // start with pump off

  // Flame sensors (ADC pins are input-only on ESP32, no pinMode needed)
  // pinMode calls for ADC pins are optional but harmless
  pinMode(FLAME_LEFT_PIN, INPUT);
  pinMode(FLAME_CENTER_PIN, INPUT);
  pinMode(FLAME_RIGHT_PIN, INPUT);

  // Initialize servos - attach to pins and set to center position
  initializeServos();
  
  // Set initial mode to manual
  manualMode = true;
  
  Serial.println("\nFireFighter Robot Initialized");
  Serial.println("Waiting for UDP commands on port 8888...\n");
}

// =========================================================
// MAIN LOOP
void loop() 
{
  // Check current mode and call appropriate handler
  if (manualMode) 
  {
    handleManualMode();
  } 
  else 
  {
    handleAutonomousMode();
  }
}
