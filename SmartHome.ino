#define REMOTEXY_MODE__ESP8266_HARDSERIAL_POINT


// RemoteXY connection settings
#define REMOTEXY_SERIAL Serial
#define REMOTEXY_SERIAL_SPEED 115200
#define REMOTEXY_WIFI_SSID "RemoteXY"
#define REMOTEXY_WIFI_PASSWORD "12345678"
#define REMOTEXY_SERVER_PORT 6377
#define REMOTEXY_ACCESS_PASSWORD "12345678"


#include <RemoteXY.h>
#include <Servo.h>


// RemoteXY GUI configuration
#pragma pack(push, 1)
uint8_t RemoteXY_CONF[] =  // 113 bytes
  { 255, 5, 0, 0, 0, 106, 0, 19, 0, 0, 0, 82, 101, 109, 111, 116, 101, 88, 89, 0,
    24, 1, 106, 200, 1, 1, 5, 0, 2, 32, 30, 43, 14, 1, 24, 16, 31, 31, 79, 78,
    0, 79, 70, 70, 0, 2, 32, 57, 43, 14, 1, 24, 16, 31, 31, 79, 78, 0, 79, 70,
    70, 0, 2, 32, 85, 43, 14, 1, 24, 16, 31, 31, 79, 78, 0, 79, 70, 70, 0, 2,
    31, 113, 43, 14, 1, 24, 16, 31, 31, 79, 78, 0, 79, 70, 70, 0, 2, 31, 142, 43,
    14, 1, 24, 16, 31, 31, 79, 78, 0, 79, 70, 70, 0 };

// this structure defines all the variables and events of your control interface
struct {

  // input variables
  uint8_t btn_light;  // =1 if switch ON and =0 if OFF, from 0 to 1
  uint8_t btn_fan;    // =1 if switch ON and =0 if OFF, from 0 to 1
  uint8_t btn_door;   // =1 if switch ON and =0 if OFF, from 0 to 1
  uint8_t btn_motor;  // =1 if switch ON and =0 if OFF, from 0 to 1
  uint8_t btn_flage;  // =1 if switch ON and =0 if OFF, from 0 to 1

  // other variable
  uint8_t connect_flag;  // =1 if wire connected, else =0

} RemoteXY;
#pragma pack(pop)

/////////////////////////////////////////////
//           END RemoteXY include          //
/////////////////////////////////////////////

#include <Servo.h>

// --- Servos ---
Servo doorServo;  // servo for door
Servo flagServo;  // servo for flag

int doorAngle = 0;
int flagAngle = 0;

// --- Pins ---
const int LIGHT_PIN = 13;  // LED / Light
const int MOTOR_PIN = 12;
const int DOOR_PIN = 11;
const int FAN_PIN = 10;
const int FLAGE_PIN = 9;

// --- Ultrasonic Sensor Pins ---
const int TRIG_PIN = 7;
const int ECHO_PIN = 6;

// --- Distance thresholds ---
const int OPEN_DISTANCE = 20;   // cm: below this, open door
const int CLOSE_DISTANCE = 30;  // cm: above this, close door

unsigned long lastSensorCheck = 0;
bool autoDoorOpened = false;

void setup() {
  RemoteXY_Init();

  pinMode(LIGHT_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  doorServo.attach(DOOR_PIN);
  flagServo.attach(FLAGE_PIN);

  doorServo.write(doorAngle);
  flagServo.write(flagAngle);
}

void loop() {
  RemoteXY_Handler();

  // --- Control Light ---
  if (RemoteXY.btn_light == 1)
    digitalWrite(LIGHT_PIN, HIGH);
  else
    digitalWrite(LIGHT_PIN, LOW);

  // --- Control Fan ---
  if (RemoteXY.btn_fan == 1)
    digitalWrite(FAN_PIN, HIGH);
  else
    digitalWrite(FAN_PIN, LOW);

  // --- Smooth Flag Control ---
  if (RemoteXY.btn_flage == 1 && flagAngle < 90) {
    for (int pos = flagAngle; pos <= 90; pos++) {
      flagServo.write(pos);
      delay(10);
    }
    flagAngle = 90;
  } else if (RemoteXY.btn_flage == 0 && flagAngle > 0) {
    for (int pos = flagAngle; pos >= 0; pos--) {
      flagServo.write(pos);
      delay(10);
    }
    flagAngle = 0;
  }

  // --- Combined Door Control (Button + Sensor) ---
  unsigned long currentMillis = millis();
  static unsigned long doorLastActionTime = 0;
  static int stableCloseCount = 0;

  if (currentMillis - lastSensorCheck >= 150) {  // faster check: every 150ms
    lastSensorCheck = currentMillis;

    // Trigger ultrasonic pulse
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(5);
    digitalWrite(TRIG_PIN, LOW);

    // Measure echo time
    long duration = pulseIn(ECHO_PIN, HIGH);
    int distance = duration * 0.034 / 2;  // convert to cm

    // --- Door Open Conditions ---
    bool openBySensor = (distance > 0 && distance < OPEN_DISTANCE);
    bool openByButton = (RemoteXY.btn_door == 1);

    // --- OPEN instantly if either triggers ---
    if ((openBySensor || openByButton) && doorAngle < 90) {
      for (int pos = doorAngle; pos <= 90; pos++) {
        doorServo.write(pos);
        delay(5);  // smooth open speed
      }
      doorAngle = 90;
      autoDoorOpened = true;
      stableCloseCount = 0;
      doorLastActionTime = millis();
    }

    // --- CLOSE faster when both off ---
    else if (!openBySensor && !openByButton && doorAngle > 0) {
      stableCloseCount++;  // short stability count

      // reduced from 5 to 2 → ~0.3s delay only
      if (stableCloseCount >= 2) {
        for (int pos = doorAngle; pos >= 0; pos--) {
          doorServo.write(pos);
          delay(10);
        }
        doorAngle = 0;
        autoDoorOpened = false;
        stableCloseCount = 0;
        doorLastActionTime = millis();
      }
    } else {
      stableCloseCount = 0;  // reset counter if object returns or button pressed
    }
  }
}