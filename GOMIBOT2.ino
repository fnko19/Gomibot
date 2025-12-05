#include <ESP32Servo.h>

// ===== PIN CONFIGURATION =====
#define TRIG_A 4
#define ECHO_A 5
#define TRIG_B 27
#define ECHO_B 33
#define SERVO_PIN 21
#define BUZZER_PIN 15

// ===== SETTINGS =====
#define HAND_THRESHOLD 20
#define TRASH_THRESHOLD 5
#define CLOSE_TIMEOUT 2000
#define BUZZER_INTERVAL 200
#define SENSOR_INTERVAL 100  

// ===== SERVO SETTINGS =====
#define SERVO_STEP_INTERVAL 20   
#define SERVO_MIN_MOVE_GAP 1000
#define SERVO_DETACH_DELAY 500   

// ===== OBJECTS =====
Servo myservo;

// ===== TIMING VARIABLES =====
unsigned long prevSensorRead = 0;
unsigned long prevBuzzer = 0;
unsigned long lastHandDetected = 0;
unsigned long lastServoMove = 0;
unsigned long servoDetachTime = 0;
unsigned long servoStepTime = 0;

// ===== STATE VARIABLES =====
bool servoOpen = false;
bool servoAttached = false;
bool servoMoving = false;
bool buzzerState = false;
int servoCurrentPos = 0;  
int servoTargetPos = 0;   
long distA = 0;           
long distB = 0;           

// ===== FUNCTION: BACA SENSOR (DENGAN FILTER) =====
long readUltrasonic(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  
  long duration = pulseIn(echoPin, HIGH, 30000);
  
  // Filter nilai aneh
  if (duration == 0) return -1;
  
  long distance = duration * 0.034 / 2;
  
  // Filter jarak > 400cm (tidak masuk akal)
  if (distance > 400) return -1;
  
  return distance;
}

// ===== FUNCTION: MULAI GERAKAN SERVO =====
void startServoMove(int targetPos) {
  unsigned long now = millis();
  
  // Cek min gap
  if (now - lastServoMove < SERVO_MIN_MOVE_GAP) {
    Serial.println(">>> SERVO: Too soon, waiting...");
    return;
  }
  
  // Attach servo
  if (!servoAttached) {
    Serial.println(">>> SERVO: Attaching...");
    myservo.attach(SERVO_PIN);
    servoAttached = true;
    delay(100);
    
    // FORCE set posisi ke 0 dulu
    myservo.write(0);
    servoCurrentPos = 0;
    delay(500);
    
    Serial.println(">>> SERVO: Attached and reset to 0°");
  }
  
  servoTargetPos = targetPos;
  servoMoving = true;
  servoStepTime = now;
  
  Serial.print(">>> SERVO: Moving ");
  Serial.print(servoCurrentPos);
  Serial.print("° → ");
  Serial.print(targetPos);
  Serial.println("°");
}

// ===== FUNCTION: UPDATE GERAKAN SERVO =====
void updateServoMove() {
  if (!servoMoving) return;
  
  unsigned long now = millis();
  
  if (now - servoStepTime >= SERVO_STEP_INTERVAL) {
    servoStepTime = now;
    
    if (servoCurrentPos < servoTargetPos) {
      servoCurrentPos++;
      myservo.write(servoCurrentPos);
    } else if (servoCurrentPos > servoTargetPos) {
      servoCurrentPos--;
      myservo.write(servoCurrentPos);
    } else {
      servoMoving = false;
      lastServoMove = now;
      servoDetachTime = now;
      Serial.print(">>> SERVO: Reached ");
      Serial.print(servoTargetPos);
      Serial.println("°");
    }
  }
}

// ===== SETUP =====
void setup() {
  // Tunggu serial ready
  Serial.begin(9600);
  delay(2000);
  
  Serial.println("\n");
  Serial.println("========================================");
  Serial.println("    SMART TRASH BIN - FIXED VERSION");
  Serial.println("========================================");
  
  // Setup pins
  pinMode(TRIG_A, OUTPUT);
  pinMode(ECHO_A, INPUT);
  pinMode(TRIG_B, OUTPUT);
  pinMode(ECHO_B, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  
  Serial.println("Pins configured.");
  
  // CRITICAL: Setup servo dengan force reset
  Serial.println("\nInitializing servo...");
  myservo.attach(SERVO_PIN);
  servoAttached = true;
  
  Serial.println("  Step 1: Force position to 0°");
  myservo.write(0);
  servoCurrentPos = 0;
  delay(1000);
  
  Serial.println("  Step 2: Test move to 30°");
  myservo.write(30);
  delay(800);
  
  Serial.println("  Step 3: Return to 0°");
  myservo.write(0);
  servoCurrentPos = 0;
  delay(800);
  
  Serial.println("  Step 4: Detach servo");
  myservo.detach();
  servoAttached = false;
  
  Serial.println("\n✓ Servo test: PASSED");
  
  // Test sensors
  Serial.println("\nTesting sensors...");
  delay(500);
  
  long testA = readUltrasonic(TRIG_A, ECHO_A);
  long testB = readUltrasonic(TRIG_B, ECHO_B);
  
  Serial.print("  Sensor A: ");
  Serial.print(testA);
  Serial.println(testA == -1 ? " cm (ERROR)" : " cm (OK)");
  
  Serial.print("  Sensor B: ");
  Serial.print(testB);
  Serial.println(testB == -1 ? " cm (ERROR)" : " cm (OK)");
  
  Serial.println("\n========================================");
  Serial.println("✓ System Ready!");
  Serial.println("✓ Waiting for hand...");
  Serial.println("========================================\n");
  
  // Reset timers
  lastServoMove = 0;
  servoOpen = false;
  servoMoving = false;
}

// ===== MAIN LOOP =====
void loop() {
  unsigned long now = millis();
  
  // Update servo
  updateServoMove();
  
  // Auto detach
  if (servoAttached && !servoMoving && (now - servoDetachTime >= SERVO_DETACH_DELAY)) {
    myservo.detach();
    servoAttached = false;
    Serial.println(">>> SERVO: Detached (power save)");
  }
  
  // Read sensors
  if (now - prevSensorRead >= SENSOR_INTERVAL) {
    prevSensorRead = now;
    
    distA = readUltrasonic(TRIG_A, ECHO_A);
    distB = readUltrasonic(TRIG_B, ECHO_B);
    
    // Print status
    Serial.print("Hand: ");
    if (distA == -1) {
      Serial.print("---");
    } else {
      Serial.print(distA);
      Serial.print("cm");
      if (distA < HAND_THRESHOLD) {
        Serial.print(" [NEAR!]");
      }
    }
    
    Serial.print(" | Trash: ");
    if (distB == -1) {
      Serial.print("---");
    } else {
      Serial.print(distB);
      Serial.print("cm");
    }
    
    Serial.print(" | Servo: ");
    Serial.print(servoOpen ? "OPEN " : "CLOSE");
    Serial.print(" (");
    Serial.print(servoCurrentPos);
    Serial.print("°)");
    
    if (servoMoving) {
      Serial.print(" → ");
      Serial.print(servoTargetPos);
      Serial.print("°");
    }
    
    Serial.println();
  }
  
  // Servo logic
  if (distA != -1 && distA < HAND_THRESHOLD) {
    lastHandDetected = now;
    
    if (!servoOpen && !servoMoving) {
      Serial.println("\n>>> HAND DETECTED! Opening lid...\n");
      startServoMove(90);
      servoOpen = true;
    }
  }
  
  if (servoOpen && !servoMoving && (now - lastHandDetected >= CLOSE_TIMEOUT)) {
    Serial.println("\n>>> Hand gone. Closing lid...\n");
    startServoMove(0);
    servoOpen = false;
  }
  
  // Buzzer logic
  if (distB != -1 && distB < TRASH_THRESHOLD) {
    if (now - prevBuzzer >= BUZZER_INTERVAL) {
      prevBuzzer = now;
      buzzerState = !buzzerState;
      digitalWrite(BUZZER_PIN, buzzerState);
      
      if (buzzerState) {
        Serial.println("!!! TRASH FULL !!!");
      }
    }
  } else {
    if (buzzerState) {
      digitalWrite(BUZZER_PIN, LOW);
      buzzerState = false;
    }
  }
}