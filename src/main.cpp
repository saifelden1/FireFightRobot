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

// ================= WIFI ACCESS POINT SETUP =================
void setupWiFiAP() 
{
  Serial.println("Initializing WiFi Access Point...");
  
  // Set WiFi mode once before retry loop
  WiFi.mode(WIFI_AP);
  
  int retries = 0;
  const int maxRetries = 3;
  
  while (retries < maxRetries) 
  {
    // Start WiFi in Access Point mode
    bool apStarted = WiFi.softAP(WIFI_SSID, WIFI_PASSWORD);
    
    if (apStarted) 
    {
      // Configure static IP address
      IPAddress local_IP(192, 168, 4, 1);
      IPAddress gateway(192, 168, 4, 1);
      IPAddress subnet(255, 255, 255, 0);
      
      if (WiFi.softAPConfig(local_IP, gateway, subnet)) 
      {
        IPAddress IP = WiFi.softAPIP();
        
        if (IP == local_IP) 
        {
          Serial.println("WiFi AP started successfully!");
          Serial.print("SSID: ");
          Serial.println(WIFI_SSID);
          Serial.print("IP Address: ");
          Serial.println(IP);
          return;  // Success!
        }
      }
    }
    
    // Retry logic
    retries++;
    Serial.print("WiFi AP start failed. Retry ");
    Serial.print(retries);
    Serial.print("/");
    Serial.println(maxRetries);
    delay(1000);
  }
  
  // All retries failed - restart the device
  Serial.println("FATAL ERROR: WiFi AP failed to start after all retries!");
  Serial.println("Restarting device in 3 seconds...");
  delay(3000);
  ESP.restart();  // Automatic software reset instead of infinite loop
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

void firefightingSequence(bool state , bool fireDetected_here)
{
    char c = '\0';
    if(state) // manual start fight
    {
        pumpOn();
        while (true) 
        {
              // if (BTSerial.available()) 
              // {
              //   c = BTSerial.read();
              //   if (c == CMD_STOP_FIGHT) 
              //   {
              //     c = 'Y' ;
              //     pumpOff();
              //     return;
              //   }
              // }
            if (BTSerial.available()) 
              {
                char c = BTSerial.read();

                    switch (c) 
                    {
                      case CMD_SERVO_ANGLE0:
                        setServo(25);
                        break;

                      case CMD_SERVO_ANGLE1:
                        setServo(40);
                        break;

                      case CMD_SERVO_ANGLE2:
                        setServo(50);
                        break;

                      case CMD_SERVO_ANGLE3:
                        setServo(60);
                        break;

                      case CMD_SERVO_ANGLE4:
                        setServo(80);
                        break;

                      case CMD_SERVO_ANGLE5:
                        setServo(85);
                        break;

                      case CMD_SERVO_ANGLE6:
                        setServo(95);
                        break;

                      case CMD_SERVO_ANGLE7:
                        setServo(100);
                        break;

                      case CMD_SERVO_ANGLE8:
                        setServo(120);
                        break;

                      case CMD_SERVO_ANGLE9:
                        setServo(130);
                        break;

                      case CMD_SERVO_STOP:
                        setServo(90);
                        pumpOff();
                        return ;
                        break;
                      // default:
                      //   setServo(90);
                      //   pumpOff();
                      //   return ;
                    }
                  }  
          }
        }   
    
    else //auto mode fight
    {
        pumpOn();
        if(fireDetected_here)
        {
          setServoLeft();
          delay(1000);
          setServoCenter();
          delay(1000);
          setServoRight();
          delay(1000);
          setServoCenter();
          delay(1000);
        }
        else 
        {
          pumpOff();
        }
    }
}


// =========================================================
// MANUAL MODE HANDLER (BLUETOOTH)
void handleManualBluetooth() 
{
  if (BTSerial.available()) 
  {
    char c = BTSerial.read();

    switch (c) 
    {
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

      case CMD_START_FIGHT:
        firefightingSequence(true, false);
        c = 'Y';
        break;
      default:
        // Unknown command: do nothing
        break;
    }
  }
}

// =========================================================
// AUTOMATIC MODE HANDLER (FIRE FIGHTING)
void handleAutomaticFireMode() 
{
  bool leftFire = false , centerFire  = false, rightFire = false;
  int leftVal   = analogRead(FLAME_LEFT_PIN);
  int centerVal = analogRead(FLAME_CENTER_PIN);
  int rightVal  = analogRead(FLAME_RIGHT_PIN);
      Serial.print("left: ");
      Serial.println(leftVal);
      Serial.println("");  
      Serial.print("center: ");
      Serial.println(centerVal);
      Serial.println("");  
      Serial.print("right: ");
      Serial.println(rightVal);
      Serial.println("");  
      delay(1000);
     // return;
if(leftVal < threshold || centerVal < threshold|| rightVal < threshold)
{


  if(leftVal < centerVal && leftVal < rightVal)
  {
    // left sensor sees more fire
    leftFire = true ; // simulate digital HIGH
    centerFire = false;
    rightFire = false;
  }
  else if (rightVal < centerVal && rightVal < leftVal)
  {
    // right sensor sees more fire
    rightFire = true ; // simulate digital HIGH
    centerFire = false;
    leftFire = false;
  }
  else if (centerVal <= leftVal && centerVal <= rightVal)
  {
    // center sensor sees more fire
    centerFire = true ; // simulate digital HIGH
    leftFire = false;
    rightFire = false;
  }
  if ( leftFire || centerFire || rightFire ) 
  {
    fireDetected = true;
      Serial.println("fireDetected");

    if (centerFire) 
    {
      while(analogRead(FLAME_CENTER_PIN) < threshold && analogRead(FLAME_CENTER_PIN) > sensorMaxValueToFight) // move until fire near
      {
        moveForward();
      }
      stopMotors();
      while(analogRead(FLAME_CENTER_PIN) < threshold )
      {
        firefightingSequence(false, fireDetected);
      }
      fireDetected = false;
      firefightingSequence(false, fireDetected);
    } 
    else if (leftFire) 
    {
      turnLeft();
      delay(500); // turn a bit to left
    } 
    else if (rightFire) 
    {
      turnRight();
      delay(500); // turn a bit to right
    }
    stopMotors();
  } 
}
  // else 
  // {
  //   // No flame detected right now
  //   pumpOff();

  //   if (fireDetected) {
  //     // Flame was there before, now gone -> stop at that place
  //     stopMotors();
  //     fireDetected = false;
  //   } else {
  //     // Search pattern when no fire yet: slow move forward
  //     moveForward();
  //   }
  // }
}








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
  
  Serial.println("\nFireFighter Robot Initialized");
  Serial.println("Waiting for UDP commands on port 8888...\n");
}

// =========================================================
// MAIN LOOP
void loop() 
{
  int switchState = digitalRead(MODE_SWITCH_PIN);

  // HIGH = manual, LOW = auto (invert if your switch wiring is opposite)
  manualMode = (switchState == HIGH);

  if (manualMode) 
  {
    handleManualBluetooth();
  } 
  else 
  {
    handleAutomaticFireMode();
  }
}
