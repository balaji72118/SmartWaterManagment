#include<WiFi.h>
#include<Firebase_ESP_Client.h>
#include "addons/TokenHelper.h"

#define WIFI_SSID "Galaxy M16"
#define WIFI_PASSWORD "balaji72118"
#define API_KEY "AIzaSyCAcwHeILqNPNGLnNxGCieztnJGeRiLA6c"
#define DATABASE_URL "https://esp32-project-demo-10b35-default-rtdb.asia-southeast1.firebasedatabase.app/"


// Firebase and WiFi configuration
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;
FirebaseData firebaseData;

// Ultrasonic Sensor Pins
#define TRIG_PIN 5
#define ECHO_PIN 18
#define TANK_HEIGHT_CM 30.0  // Adjust to your tank height in cm

// Flow Sensor Pins
#define FLOW_SENSOR_1 25
#define FLOW_SENSOR_2 26

// Pressure Sensor Pin
#define PRESSURE_SENSOR_PIN 34

//Relay module for solinoid Value
#define RELAY_PIN 14

// Constants
const float PULSES_PER_LITER = 450.0;
const float FLOW_THRESHOLD = 1.5;    // L/min
const float PRESSURE_THRESHOLD = 5.0; // kPa

// MPX5010DP Calibration
const float ADC_RESOLUTION = 4095.0;
const float VREF = 3.3;
const float ZERO_PRESSURE_VOLTAGE = 0.2;
const float SENSITIVITY = 0.009; // V/kPa

volatile int pulseCount1 = 0;
volatile int pulseCount2 = 0;

float totalLiters1 = 0;
float totalLiters2 = 0;

void IRAM_ATTR pulseCounter1() {
  pulseCount1++;
}

void IRAM_ATTR pulseCounter2() {
  pulseCount2++;
}

void setup() {

//for solinoid value
pinMode(RELAY_PIN, OUTPUT);
digitalWrite(RELAY_PIN, LOW); // Start OFF

//ultrasonic sensor
pinMode(TRIG_PIN, OUTPUT);
pinMode(ECHO_PIN, INPUT);

  Serial.begin(115200);
   // Flow sensor setup
  pinMode(FLOW_SENSOR_1, INPUT_PULLUP);
  pinMode(FLOW_SENSOR_2, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(FLOW_SENSOR_1), pulseCounter1, FALLING);
  attachInterrupt(digitalPinToInterrupt(FLOW_SENSOR_2), pulseCounter2, FALLING);

  // Connect to Wi-Fi
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(300);
  }


  Serial.println();
  Serial.print("Connected with IP: ");
  Serial.println(WiFi.localIP());
  Serial.println();

  // Set Firebase credentials
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  // Sign up
  if (Firebase.signUp(&config, &auth, "", "")) {
    Serial.println("signUp OK");
  } else {
    Serial.printf("%s\n", config.signer.signupError.message.c_str());
  }

  // Setup token status callback
  config.token_status_callback = tokenStatusCallback;

  // Initialize Firebase
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}
 

float readPressurekPa() {
  int adcValue = analogRead(PRESSURE_SENSOR_PIN);
  float voltage = (adcValue / ADC_RESOLUTION) * VREF;
  float pressure_kPa = (voltage - ZERO_PRESSURE_VOLTAGE) / SENSITIVITY;
  return constrain(pressure_kPa, 0, 10);
}



void loop() {
  // Check if Firebase is ready

  //ultrosonic sensor
  // Trigger ultrasonic sensor
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Read echo
  long duration = pulseIn(ECHO_PIN, HIGH);
  float distance = (duration * 0.0343) / 2;
  distance = constrain(distance, 0, TANK_HEIGHT_CM);

  float levelPercent = ((TANK_HEIGHT_CM - distance) / TANK_HEIGHT_CM) * 100.0;

  // Show in serial monitor
  Serial.print("Distance_cm: ");
  Serial.println(distance);
  Serial.print("Level_percent: ");
  Serial.println(levelPercent);
  Serial.println("-------------------------");
  // Send data to Firebase
  if (Firebase.RTDB.setFloat(&firebaseData, "/WaterTank/Distance_cm", distance)) {
    Serial.println("Distance sent to Firebase");
  } else {
    Serial.println("Failed to send Distance");
    Serial.println(firebaseData.errorReason());
  }

  if (Firebase.RTDB.setFloat(&firebaseData, "/WaterTank/Level_percent", levelPercent)) {
    Serial.println("Water Level sent to Firebase");
  } else {
    Serial.println("Failed to send Water Level");
    Serial.println(firebaseData.errorReason());
  }

  delay(3000);  // Delay between readings (3 seconds)

// Read pulse counts
  int count1 = pulseCount1;
  int count2 = pulseCount2;
  pulseCount1 = 0;
  pulseCount2 = 0;

  // Calculate flow
  float flowRate1 = (count1 / PULSES_PER_LITER) * 60.0;
  float flowRate2 = (count2 / PULSES_PER_LITER) * 60.0;

  totalLiters1 += count1 / PULSES_PER_LITER;
  totalLiters2 += count2 / PULSES_PER_LITER;

  // Read pressure
  float pressure = readPressurekPa();

  // Check for alert
  bool flowAlert = (flowRate1 < FLOW_THRESHOLD || flowRate2 < FLOW_THRESHOLD);
  bool pressureAlert = (pressure < PRESSURE_THRESHOLD);
  bool systemAlert = flowAlert || pressureAlert;

  // Serial monitor
  Serial.println("===== SYSTEM STATUS =====");
  Serial.printf("Flow1: %.2f L/min | Total: %.2f L\n", flowRate1, totalLiters1);
  Serial.printf("Flow2: %.2f L/min | Total: %.2f L\n", flowRate2, totalLiters2);
  Serial.printf("Pressure: %.2f kPa\n", pressure);
  Serial.printf("⚠️ Alert: %s\n", systemAlert ? "YES" : "NO");
  Serial.println("=========================");

  // Firebase upload
    FirebaseData firebaseData;
    flowRate1 = 10.5;
    flowAlert = true;

    if (Firebase.RTDB.setFloat(&firebaseData, "/FlowSensor1/FlowRate_Lpm", flowRate1)) {
      Serial.println("Flow rate updated");
    } else {
      Serial.println(firebaseData.errorReason());
    }
      if (Firebase.RTDB.setFloat(&firebaseData, "/FlowSensor1/TotalVolume_L", totalLiters1)) {
      Serial.println("Flow rate updated");
    } else {
      Serial.println(firebaseData.errorReason());
    }
      if (Firebase.RTDB.setFloat(&firebaseData, "/FlowSensor2/FlowRate_Lpm", flowRate2)) {
      Serial.println("Flow rate updated");
    } else {
      Serial.println(firebaseData.errorReason());
    }
      if (Firebase.RTDB.setFloat(&firebaseData, "/FlowSensor2/TotalVolume_L", totalLiters2)) {
      Serial.println("Flow rate updated");
    } else {
      Serial.println(firebaseData.errorReason());
    }
    if (Firebase.RTDB.setFloat(&firebaseData, "/PressureSensor/Pressure_kPa", pressure)) {
      Serial.println("Flow rate updated");
    } else {
      Serial.println(firebaseData.errorReason());
    }

    if (Firebase.RTDB.setBool(&firebaseData, "/SystemStatus/FlowAlert", flowAlert)) {
      Serial.println("Flow alert updated");
    } else {
      Serial.println(firebaseData.errorReason());
    }
    if (Firebase.RTDB.setBool(&firebaseData, "/SystemStatus/PressureAlert", pressureAlert)) {
      Serial.println("Flow alert updated");
    } else {
      Serial.println(firebaseData.errorReason());
    }
    if (Firebase.RTDB.setBool(&firebaseData, "/SystemStatus/SystemAlert", systemAlert)) {
      Serial.println("Flow alert updated");
    } else {
      Serial.println(firebaseData.errorReason());
    }

    //solinoid relay module
    if (Firebase.ready()) {

    if (Firebase.RTDB.getString(&firebaseData, "/Solenoid/State")) {
    String state = firebaseData.stringData();
    Serial.print("Firebase State: ");
    Serial.println(state);

    if (state == "ON") {
      digitalWrite(RELAY_PIN, HIGH); // Turn ON solenoid
    } else if (state == "OFF") {
      digitalWrite(RELAY_PIN, LOW); // Turn OFF solenoid
    }
    } else {
      Serial.print("Firebase read error: ");
      Serial.println(firebaseData.errorReason());
    }

    delay(1000); // check every second
    } else {
    Serial.println("Firebase not ready.");
  }
}

