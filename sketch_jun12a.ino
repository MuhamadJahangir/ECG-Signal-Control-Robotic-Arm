#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

// ==========================================
// 1. HARDWARE CONFIGURATION
// ==========================================
const int EMG_PIN = A0;
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver();

#define SERVO_MIN 200 // Hand Fully Open
#define SERVO_MAX 450 // Hand Fully Closed

// ==========================================
// 2. SIGNAL PROCESSING VARIABLES
// ==========================================
const unsigned long SAMPLE_INTERVAL_MS = 5;
unsigned long previousMillis = 0;

const unsigned long PRINT_INTERVAL_MS = 50;
unsigned long previousPrintMillis = 0;

const int WINDOW_SIZE = 50;
int readings[WINDOW_SIZE];
int readIndex = 0;

float dynamicBaseline = 0;

// 🔥 LOCKED RANGE: 100 to 200
const int EMG_THRESHOLD = 100; 
const int MAX_EMG_FLEX = 200;  

// ==========================================
// 3. SETUP ROUTINE
// ==========================================
void setup() {
  Serial.begin(115200);
  pinMode(EMG_PIN, INPUT);

  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(50);

  for (int i = 0; i < WINDOW_SIZE; i++) { readings[i] = 0; }

  long sum = 0;
  for (int i = 0; i < 200; i++) {
    sum += analogRead(EMG_PIN);
    delay(5);
  }
  dynamicBaseline = sum / 200.0;
  delay(1000);
}

// ==========================================
// 4. MAIN LOOP
// ==========================================
void loop() {
  unsigned long currentMillis = millis();

  if (currentMillis - previousMillis >= SAMPLE_INTERVAL_MS) {
    previousMillis = currentMillis;

    int rawValue = analogRead(EMG_PIN);

    if (abs(rawValue - dynamicBaseline) < 50) {
      dynamicBaseline = (0.001 * rawValue) + (0.999 * dynamicBaseline);
    }

    int centeredValue = rawValue - (int)dynamicBaseline;
    readings[readIndex] = centeredValue;
    readIndex = (readIndex + 1) % WINDOW_SIZE;

    unsigned long sumOfSquares = 0;
    for (int i = 0; i < WINDOW_SIZE; i++) {
      long val = readings[i];
      sumOfSquares += (val * val);
    }

    int rmsEMG = sqrt(sumOfSquares / WINDOW_SIZE);

    // --- STEP B: CONTROL LOGIC ---
    int pulseLength;
    
    if (rmsEMG < EMG_THRESHOLD) {
      // Anything below 100 results in the Open position
      pulseLength = SERVO_MIN; 
    } 
    else {
      // Scale muscle signal (100-200) to servo pulse (200-450)
      pulseLength = map(rmsEMG, EMG_THRESHOLD, MAX_EMG_FLEX, SERVO_MIN, SERVO_MAX);
    }
    
    // Ensure the pulse stays within mechanical limits
    pulseLength = constrain(pulseLength, SERVO_MIN, SERVO_MAX);

    for (int servoNum = 0; servoNum < 5; servoNum++) {
      pwm.setPWM(servoNum, 0, pulseLength);
    }

    // --- STEP C: SERIAL MONITOR ---
    if (currentMillis - previousPrintMillis >= PRINT_INTERVAL_MS) {
      previousPrintMillis = currentMillis;
      Serial.print("RMS_Muscle:");
      Serial.print(rmsEMG);
      Serial.print(",");
      Serial.print("Servo_Position:");
      Serial.println(pulseLength);
    }
  }
}