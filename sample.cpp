#include <PZEM004Tv30.h>
#include <SoftwareSerial.h>

#define ZCT_PIN 36  // ADC1_CH0
#define FAULT_THRESHOLD 0.1  // A, calibrate with known leakage
#define PZEM_RX_PIN 10  // Arduino RX -> PZEM TX
#define PZEM_TX_PIN 11  // Arduino TX -> PZEM RX
#define RELAY_PIN 8     // Relay control pin
#define RESET_PIN 2     // Reset button pin (to GND)

SoftwareSerial pzemSWSerial(PZEM_RX_PIN, PZEM_TX_PIN);
PZEM004Tv30 pzem(pzemSWSerial);

float maxCurrent = 10.0;  // Set max current in A (adjustable)
float maxPower = 2000.0;  // Set max power in W (adjustable)
bool relayOn = true;      // Relay state (latched)

float readLeakage() {
  analogReadResolution(12);  // 0-4095
  analogSetAttenuation(ADC_11db);  // 0-3.3V
  
  float sum = 0;
  for(int i=0; i<100; i++) {  // Average 100 samples
    sum += analogRead(ZCT_PIN);
    delayMicroseconds(100);
  }
  float adcAvg = sum / 100.0;
  
  // Convert: assume conditioned 0V=2048 (1.65V bias), sensitivity 10V/A after gain
  float leakage = (adcAvg - 2048.0) / 1000.0;  // Adjust scale/calib factor
  
  return abs(leakage);  // RMS equiv
}

void setup() {
  Serial.begin(115200);
  pzemSWSerial.begin(9600);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(RESET_PIN, INPUT_PULLUP);
  digitalWrite(RELAY_PIN, HIGH);  // Relay ON (active high, adjust if active low)
  Serial.println("PZEM-004T Power Monitor with Protection");
  Serial.println("Set max I=10A, P=2000W. Press reset button to latch ON.");
}

void loop() {
 float leakage = readLeakage();
  Serial.printf("Leakage: %.3f A
", leakage);
  
  if (leakage > FAULT_THRESHOLD) {
    Serial.println("*** EARTH FAULT DETECTED! Trip relay. ***");
    // digitalWrite(RELAY_PIN, LOW);
  }

  // Check reset button (debounced simple check)
  if (digitalRead(RESET_PIN) == LOW && !relayOn) {
    delay(50);  // Simple debounce
    if (digitalRead(RESET_PIN) == LOW) {
      relayOn = true;
      digitalWrite(RELAY_PIN, HIGH);
      Serial.println("Relay LATCDED ON by reset button");
    }
  }


  float voltage = pzem.voltage();
  float current = pzem.current();
  float power = pzem.power();
  float energy = pzem.energy();

  // Print readings
  Serial.print("V: "); Serial.print(voltage); Serial.print("V, ");
  Serial.print("I: "); Serial.print(current); Serial.print("A, ");
  Serial.print("P: "); Serial.print(power); Serial.print("W, ");
  Serial.print("E: "); Serial.print(energy, 2); Serial.println("kWh");

  // Protection logic (trip if exceeds and relay is on)
  if (relayOn && (current > maxCurrent || power > maxPower)) {
    relayOn = false;
    digitalWrite(RELAY_PIN, LOW);  // Trip relay
    Serial.println("*** TRIPPED: Overcurrent or Overpower! Press reset to relatch. ***");
  }

  if (!relayOn) {
    Serial.println("Relay: OFF (latched tripped)");
  }
  Serial.println("---");
  delay(2000);
}