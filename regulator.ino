// Hydroponic EC/pH regulator. Reference design, NOT tested on hardware.
#include <OneWire.h>
#include <DallasTemperature.h>

const byte PH_PIN = A0, EC_PIN = A1, TEMP_PIN = 2;
const byte PUMP_A = 5, PUMP_B = 6, PUMP_PH_DOWN = 7;

// Keep false until sensors are calibrated and readings are checked.
const bool DOSING_ENABLED = false;

// Calibration: replace with your own measured values
const float V_PH7 = 2.50, V_PH4 = 3.03;  // volts in pH 7 and pH 4 buffers
const float EC_FACTOR = 1.00;            // mS/cm per volt

// Example settings: choose values for your crop and reservoir
const float EC_MIN = 1.4, PH_MAX = 6.3;
const unsigned long DOSE_MS = 1000;      // one small dose
const unsigned long MIX_MS = 300000UL;   // 5 min mixing
const byte MAX_DOSES = 5;                // limit between resets

OneWire wire(TEMP_PIN);
DallasTemperature tempSensor(&wire);
byte doses = 0;

// Average several samples to reduce noise
float readVolts(byte pin) {
  long sum = 0;
  for (byte i = 0; i < 20; i++) { sum += analogRead(pin); delay(20); }
  return sum / 20.0 * 5.0 / 1023.0;
}

void runPump(byte pin) {
  digitalWrite(pin, HIGH);
  delay(DOSE_MS);
  digitalWrite(pin, LOW);
}

void setup() {
  const byte pumps[] = {PUMP_A, PUMP_B, PUMP_PH_DOWN};
  for (byte i = 0; i < 3; i++) {
    digitalWrite(pumps[i], LOW);
    pinMode(pumps[i], OUTPUT);
  }
  Serial.begin(9600);
  tempSensor.begin();
}

void loop() {
  tempSensor.requestTemperatures();
  float t = tempSensor.getTempCByIndex(0);

  // Two-point linear pH calibration
  float ph = 7.0 + (readVolts(PH_PIN) - V_PH7) * (4.0 - 7.0) / (V_PH4 - V_PH7);
  // Assumes a linear EC module; compensates to 25 C at about 2% per degree
  float ec = readVolts(EC_PIN) * EC_FACTOR / (1.0 + 0.02 * (t - 25.0));

  Serial.print("T="); Serial.print(t);
  Serial.print(" pH="); Serial.print(ph);
  Serial.print(" EC="); Serial.println(ec);

  // Basic plausibility check: no dosing on out-of-range readings
  bool valid = t > 5 && t < 40 && ph > 3 && ph < 9 && ec > 0.2 && ec < 4;

  if (!valid) {
    Serial.println("Invalid reading: no dosing");
  } else if (DOSING_ENABLED && doses < MAX_DOSES) {
    // Correct EC first, because adding nutrients can change pH
    if (ec < EC_MIN) {
      runPump(PUMP_A); delay(30000); runPump(PUMP_B); doses++;
    } else if (ph > PH_MAX) {
      runPump(PUMP_PH_DOWN); doses++;
    }
  }
  delay(MIX_MS);
}
