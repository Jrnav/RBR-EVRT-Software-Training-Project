#include <Arduino.h>

// Pin definitions (using Arduino pin numbers)
const uint8_t APPS_5V_PIN = A0;    // PC0
const uint8_t APPS_3V3_PIN = A1;   // PC1
const uint8_t BRAKE_PIN = A3;      // PC3
const uint8_t START_BUTTON_PIN = 18;  // A4, PC4 as digital
const uint8_t BRAKE_LIGHT_PIN = 2;    // PD2
const uint8_t BUZZER_PIN = 4;         // PD4
const uint8_t DRIVE_LED_PIN = 3;      // PD3

// Constants
const float BRAKE_THRESHOLD = 0.2;    // 20% depression to consider brakes "depressed"
const float APPS_FAULT_THRESHOLD = 0.1;  // 10% difference for fault
const unsigned long STARTIN_HOLD_TIME = 2000;  // 2 seconds
const unsigned long BUZZIN_TIME = 2000;        // 2 seconds
const unsigned long APPS_FAULT_TIME = 100;     // 100 ms
const bool FLIP_MOTOR = false;                 // Set to true to flip motor direction

// State enum
enum State {
  INIT,
  STARTIN,
  BUZZIN,
  DRIVE
};

// Global variables
State currentState = INIT;
unsigned long stateStartTime = 0;
unsigned long faultStartTime = 0;
int16_t torque = 0;

void setup() {
  // Initialize pins
  pinMode(START_BUTTON_PIN, INPUT);
  pinMode(BRAKE_LIGHT_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(DRIVE_LED_PIN, OUTPUT);

  // Initial states
  digitalWrite(BRAKE_LIGHT_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(DRIVE_LED_PIN, LOW);

  // For analog reads, default reference (5V)
}

void loop() {
  // Read inputs
  int apps5V = analogRead(APPS_5V_PIN);    // 0-1023
  int apps3V3 = analogRead(APPS_3V3_PIN);  // 0-~675 (for 3.3V max)
  int brake = analogRead(BRAKE_PIN);       // 0-1023, assuming 5V
  bool startButton = digitalRead(START_BUTTON_PIN) == HIGH;  // Assume active HIGH

  // Normalize readings to 0.0 - 1.0
  float normApps5V = apps5V / 1023.0;
  float normApps3V3 = apps3V3 / (1023.0 * 3.3 / 5.0);  // Scale to match 5V range equivalent
  float normBrake = brake / 1023.0;

  // Always handle brake light
  digitalWrite(BRAKE_LIGHT_PIN, (normBrake > BRAKE_THRESHOLD) ? HIGH : LOW);

  // State machine
  switch (currentState) {
    case INIT:
      torque = 0;
      digitalWrite(BUZZER_PIN, LOW);
      digitalWrite(DRIVE_LED_PIN, LOW);

      // Transition to STARTIN if start button pushed and brakes depressed
      if (startButton && (normBrake > BRAKE_THRESHOLD)) {
        currentState = STARTIN;
        stateStartTime = millis();
      }
      break;

    case STARTIN:
      torque = 0;
      digitalWrite(BUZZER_PIN, LOW);
      digitalWrite(DRIVE_LED_PIN, LOW);

      // Back to INIT if brakes released or button not held
      if (!startButton || (normBrake <= BRAKE_THRESHOLD)) {
        currentState = INIT;
      } else {
        // If held for >= 2s, to BUZZIN
        if (millis() - stateStartTime >= STARTIN_HOLD_TIME) {
          currentState = BUZZIN;
          stateStartTime = millis();
        }
      }
      break;

    case BUZZIN:
      torque = 0;
      digitalWrite(BUZZER_PIN, HIGH);
      digitalWrite(DRIVE_LED_PIN, LOW);

      // After 2s, to DRIVE
      if (millis() - stateStartTime >= BUZZIN_TIME) {
        currentState = DRIVE;
        faultStartTime = 0;  // Reset fault timer
      }
      break;

    case DRIVE:
      digitalWrite(BUZZER_PIN, LOW);
      digitalWrite(DRIVE_LED_PIN, HIGH);

      // Check for APPS fault
      float appsDiff = abs(normApps5V - normApps3V3);
      if (appsDiff > APPS_FAULT_THRESHOLD) {
        if (faultStartTime == 0) {
          faultStartTime = millis();
        }
        if (millis() - faultStartTime >= APPS_FAULT_TIME) {
          torque = 0;
          currentState = INIT;
          faultStartTime = 0;
          break;  // Exit early
        }
      } else {
        faultStartTime = 0;
      }

      // Calculate average pedal position
      float avgPedal = (normApps5V + normApps3V3) / 2.0;

      // Calculate torque
      if (FLIP_MOTOR) {
        torque = -static_cast<int16_t>(avgPedal * 32768.0);  // -32768 to 0
      } else {
        torque = static_cast<int16_t>(avgPedal * 32767.0);   // 0 to 32767
      }
      break;
  }

  // In Part 1, torque is calculated but not sent anywhere yet
}