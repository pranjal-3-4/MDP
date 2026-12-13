// VoltIQ - Wokwi ESP32 energy-monitor simulation.
//
// This is the original LCD sketch (pin mapping, scaling, 20x4 layout, 200 ms
// incremental LCD refresh) with ONE addition: a JSON line on UART0 once per
// second for voltiq-bridge.
//
//   GPIO34 pot -> CURRENT  0..0.5 A
//   GPIO35 pot -> VOLTAGE  180..260 V
//   LCD 20x4 I2C 0x27 (SDA 21, SCL 22)
//   Power factor 0.90 and frequency 50 Hz are constants (there are only two pots).
//
// UART0 @115200 carries ONLY these lines that start with '{' (hop A of
// architecture.md):
//   {"seq":42,"uptime_ms":42010,"voltage_v":231.4,"current_a":0.212,
//    "power_w":44.1,"energy_wh":0.4821,"power_factor":0.90,"frequency_hz":50.0}
// Anything else printed on Serial must NOT start with '{'; the bridge ignores it.
//
// Units on the wire: Wh (the LCD still shows kWh, as before).

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 20, 4);

const int CURRENT_PIN = 34;  // as in the original Wokwi project
const int VOLTAGE_PIN = 35;

const float POWER_FACTOR = 0.90f;
const float FREQUENCY_HZ = 50.0f;

const unsigned long LCD_PERIOD_MS = 200;
const unsigned long JSON_PERIOD_MS = 1000;

float voltage = 230.0f;
float current = 0.0f;
float power = 0.0f;
double energyWh = 0.0;  // double: a float would stop accumulating small steps after a while

unsigned long lastLcdUpdate = 0;
unsigned long lastJsonUpdate = 0;
unsigned long lastEnergyUpdate = 0;
unsigned long seq = 0;

// Last text shown on each row, so only changed characters are rewritten.
String oldVoltage = "";
String oldCurrent = "";
String oldPower = "";
String oldEnergy = "";

// Update only characters that differ.
void updateField(int col, int row, String value, String &oldValue) {
  // Pad so a shorter value erases the tail of the previous one.
  while (value.length() < oldValue.length()) {
    value += ' ';
  }

  const unsigned int maxLength =
      value.length() > oldValue.length() ? value.length() : oldValue.length();

  for (unsigned int i = 0; i < maxLength; i++) {
    const char newChar = i < value.length() ? value[i] : ' ';
    const char oldChar = i < oldValue.length() ? oldValue[i] : '\0';

    if (newChar != oldChar) {
      lcd.setCursor(col + i, row);
      lcd.print(newChar);
    }
  }

  oldValue = value;
}

// One JSON line for voltiq-bridge. Field names match device_frame.hpp.
void emitJson(unsigned long now) {
  char buf[200];
  const int n = snprintf(
      buf, sizeof buf,
      "{\"seq\":%lu,\"uptime_ms\":%lu,\"voltage_v\":%.1f,\"current_a\":%.3f,"
      "\"power_w\":%.1f,\"energy_wh\":%.4f,\"power_factor\":%.2f,\"frequency_hz\":%.1f}",
      seq, now, voltage, current, power, energyWh, POWER_FACTOR, FREQUENCY_HZ);
  if (n > 0 && n < (int)sizeof buf) {
    Serial.println(buf);
    seq++;
  }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcd.clear();

  // Static labels are printed only once.
  lcd.setCursor(0, 0);
  lcd.print("Voltage:");

  lcd.setCursor(0, 1);
  lcd.print("Current:");

  lcd.setCursor(0, 2);
  lcd.print("Power:");

  lcd.setCursor(0, 3);
  lcd.print("Energy:");

  Serial.println("VoltIQ Wokwi firmware: one JSON line per second on UART0");

  lastLcdUpdate = millis();
  lastJsonUpdate = lastLcdUpdate;
  lastEnergyUpdate = lastLcdUpdate;
}

void loop() {
  const unsigned long now = millis();

  // Read simulated voltage and current controls.
  const int currentADC = analogRead(CURRENT_PIN);
  const int voltageADC = analogRead(VOLTAGE_PIN);

  // Rounded to the resolution the wire format carries (V 0.1, A 0.001, W 0.1)
  // so the LCD, the JSON and the app all show the same, self-consistent numbers.
  current = roundf((currentADC / 4095.0f) * 0.5f * 1000.0f) / 1000.0f;
  voltage = roundf((180.0f + (voltageADC / 4095.0f) * 80.0f) * 10.0f) / 10.0f;

  // Simulated active power.
  power = roundf(voltage * current * POWER_FACTOR * 10.0f) / 10.0f;

  // Integrate energy over the elapsed simulation time (Wh).
  const double elapsedHours = (now - lastEnergyUpdate) / 3600000.0;
  energyWh += power * elapsedHours;
  lastEnergyUpdate = now;

  // Refresh the LCD at most every 200 ms.
  if (now - lastLcdUpdate >= LCD_PERIOD_MS) {
    lastLcdUpdate = now;

    updateField(9, 0, String(voltage, 1) + " V", oldVoltage);
    updateField(9, 1, String(current, 3) + " A", oldCurrent);
    updateField(9, 2, String(power, 1) + " W", oldPower);
    updateField(9, 3, String(energyWh / 1000.0, 5) + " kWh", oldEnergy);
  }

  // One machine-readable line per second.
  if (now - lastJsonUpdate >= JSON_PERIOD_MS) {
    lastJsonUpdate = now;
    emitJson(now);
  }

  delay(20);
}
