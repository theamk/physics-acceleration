// install: TM1637 by Avishay Opaz, 1.2.0
#include <TM1637Display.h>
TM1637Display display(10, 11);

// IR receiver: D2; TX: D1, RX: D0
const int OUTPUT_BUZZER = 3;
const int LED_RED    = 4; // LEDs, active high
const int LED_GREEN  = 5;
const int LED_BLUE   = 6;
const int LED_YELLOW = 7;
const int BUTTON_K2   = 8; // button, active low
const int BUTTON_K1   = 9;
// TM1637 display @ D10 and D11
// DHT11 Sensor: D12
const int INPUT_POT   = A0; // blue potentiomete
const int INPUT_TEMP  = A1; // NTC
const int INPUT_LIGHT = A2;
const int INPUT_VOLT  = A3;
// 24C02 EEPROM: standard I2C pins (A4 SCK, A5 SDA), I2C ADDR 0x57

// SENSOR: CJVL53L0XV2  (i2c addr 0x29)
// library: Adafruit_VL53L0X 1.2.4
#include <Adafruit_VL53L0X.h>

Adafruit_VL53L0X lox;

bool out_enabled = false;

void setup() {
  display.setBrightness(7);
  Serial.begin(115200);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);

  pinMode(BUTTON_K1, INPUT_PULLUP);
  pinMode(BUTTON_K2, INPUT_PULLUP);

  Serial.println("*** Initializing sensor");
  
  if (!lox.begin(VL53L0X_I2C_ADDR, true /*debug*/)) {
    Serial.println("*** Sensor init failed");
    display.showNumberDec(999);
    // blink red forever
    while (1) {
      pinMode(LED_RED, 1); delay(100);
      pinMode(LED_RED, 0); delay(100);
    };
  }
  if (1) {
    // a single measurement in verbose mode
    VL53L0X_RangingMeasurementData_t meas;
    int err = lox.getSingleRangingMeasurement(&meas, true /*print debug info*/);
    if (err) {
      Serial.print("lox.getSingleRangingMeasurement error: ");
      Serial.println(err);
    }
  }
  lox.startRangeContinuous();
  display.showNumberDec(1);
  Serial.println(F("*** READY"));
  if (!out_enabled) {
    Serial.println(F("*** Press button to start sending data"));
  }
}

int read_count = 0;
int err_code = 0;

void loop() {
  if (digitalRead(BUTTON_K2) == 0) {
    out_enabled = false;
  } else if (digitalRead(BUTTON_K1) == 0) {
    out_enabled = true;
  };
                  
  if (!lox.isRangeComplete()) {
    digitalWrite(LED_GREEN, 0);
    return;
  }
 
  uint16_t range = lox.readRangeResult();

  // Yellow on means measurement is sus
  digitalWrite(LED_YELLOW, lox.readRangeStatus() != 0);

  if (range == 0xffff) {
   //VL53L0X_RangingMeasurementData_t rdata;
   //VL53L0X_Error status = lox.getRangingMeasurement(&rdata);
   //if (status != VL53L0X_ERROR_NONE) {

    // error - show red led and stop
    digitalWrite(LED_RED, 1);
    int new_err_code = lox.readRangeStatus() + 100;
    if (err_code != new_err_code) {
      err_code = new_err_code;
      Serial.print(F("*** Measurement fail: "));
      Serial.println(err_code);
      display.showNumberDecEx(err_code, 0b11110000);
    };
    return;
  }
  if (err_code) {
    Serial.println(F("*** Measurement recovered"));
    err_code = 0;
  }
  digitalWrite(LED_RED, 0);
  //digitalWrite(LED_GREEN, read_count & 1);
  digitalWrite(LED_GREEN, 1);
  read_count++;

  unsigned long now = millis();
  static unsigned long last_t = 0;
  int16_t dt = (now - last_t);
  last_t = now;

  if (dt <= 0) { dt = 1; };
  
  static float x = 0;   // in m
  x = x  * 0.9 + (range / 1000.0) * 0.1;
  static float last_x = 0;  
  float dx = x - last_x;
  last_x = x;
  // dx is meters, dt is millisecond -> need to scale to m/s
  float vel = dx * 1000.0 / dt;

  static float last_vel = 0;
  float acc = (vel - last_vel) * 1000.0 / dt;
  last_vel = vel;

  digitalWrite(LED_BLUE, out_enabled);
  if (out_enabled) {
    Serial.print("x:"); Serial.print(x, 3);
    //Serial.print("\tdt:"); Serial.print(dt); // dt is in 49-50 mS range
    Serial.print("\tv:"); Serial.print(vel, 2);
    Serial.print("\ta:"); Serial.print(acc, 2);
    Serial.println();
  }
  /// show 123 as 0.123 (with dot)
  display.showNumberDecEx(x * 1000.0 + 0.5, 0b10000000, true);
}
