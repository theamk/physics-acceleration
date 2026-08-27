// install: TM1637 by Avishay Opaz, 1.2.0
#include <TM1637Display.h>

// install: PinChangeInterrupt by NicoHood, 1.2.9
#include <PinChangeInterrupt.h>

// docs: https://github.com/avishorp/TM1637/blob/master/TM1637Display.h
TM1637Display display(10, 11);

/*
INSTRUCTIONS:

- Use Arduino with RED SHIELD ()"OPEN-SMART Rich Shield")
- Connect "start" sensor to I2C pins in top-left corner: 
    - GND to GND, VCC to VCC, OUT or DO to SDA
- Connect "stop" sensor to I2C pins in top-left corner: 
    - GND to GND, VCC to VCC, OUT or DO to SCL

- Buttons:
  - LEFT button is "ARM". Press to ARM, hold for a long time to clear readings
  - RIGHT button is "START/STOP". Not useful in experiment, can be used for manual timing

- LEDs:
  - YELLOW led mean "experiment ready". It is lit when waiting for START or STOP signals.
  - BLUE led mean "good reading". It is lit when START/STOP signal came from sensor. 
     It is off when start/stop button was used (and the data quality is therefore bad)
  - GREEN led blinks when "start" input changes state
  - RED led blinks when "stop" input changes state (low->high or high->low)

- Operations
  - Connect all sensors, power up device
  - Setup equipment. Watch RED and GREEN leds to make sure they trigger at START and STOP points
  - Press LEFT button (ARM). The yellow light comes on, letters dance. This board now waits for START.
  - Run experiment. It should trigger START and STOP buttons.
  - Once experiment done, timer stops and BLUE light comes on, meaning "good reading". Record the time.
  - When ready to run another trial, press left button (ARM) again
  - If you want to clear readings, long-press left button

*/

// IR receiver: D2; TX: D1, RX: D0
const int OUTPUT_BUZZER = 3;
const int LED_RED    = 4;  // red LED - blinks when STOP chages
const int LED_GREEN  = 5;  // green LED - blinks when START changes
const int LED_BLUE   = 6;  // blue led 
const int LED_YELLOW = 7;  // yellow led
const int BUTTON_K1   = 8; // right button, START/STOP
const int BUTTON_K2   = 9; // left button, ARM
const int I2C_SDA     = A4;
const int I2C_SCL     = A5;

// sensor idle value, will not go ready if sensor is not idle
// use 0/1 to enable, -1 to disable (any sensor change works)
const int IDLE_VALUE = 0;  

const int INPUT_START = A4; // SDA
const int INPUT_STOP = A5; // SCL

volatile unsigned long t_start = 0;
volatile unsigned long t_stop = 0;
volatile uint8_t start_blink = 0;
volatile uint8_t stop_blink = 0;

#define MODE_RESET    0
#define MODE_ARMED    1   
#define MODE_TICKING  2  // t_start can be read
#define MODE_DONE     3  // t_elapsed can be read
volatile char mode = MODE_RESET;

void startChanged(void) {
  start_blink = 5;
  if (mode == MODE_ARMED) {
    t_start = millis();
    mode = MODE_TICKING;
  }
}

void stopChanged(void) {
  stop_blink = 5;
  if (mode == MODE_TICKING) {
    t_stop = millis();
    mode = MODE_DONE;
  }
}

void setup() {
  display.setBrightness(7);
  Serial.begin(115200);

  pinMode(INPUT_START, INPUT_PULLUP);
  pinMode(INPUT_STOP, INPUT_PULLUP);
  
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(BUTTON_K1, INPUT_PULLUP);
  pinMode(BUTTON_K2, INPUT_PULLUP);

  // docs: https://github.com/NicoHood/PinChangeInterrupt
  attachPCINT(digitalPinToPCINT(INPUT_START), startChanged, CHANGE);
  attachPCINT(digitalPinToPCINT(INPUT_STOP), stopChanged, CHANGE);
}

int arm_long_pressed = 0;
int start_stop_pressed = 0;
bool manual_override = false;

void loop() {
  int show_nonidle = (millis() % 256) > 128;

  if (start_blink) {
    digitalWrite(LED_GREEN, HIGH);
    start_blink--;
  } else if (mode == MODE_RESET && show_nonidle && IDLE_VALUE != -1 && IDLE_VALUE != digitalRead(INPUT_START)) {
    digitalWrite(LED_GREEN, HIGH);
  } else {
    digitalWrite(LED_GREEN, LOW);
  }
  if (stop_blink) {
    digitalWrite(LED_RED, HIGH);
    stop_blink--;
  } else if (mode == MODE_RESET && show_nonidle && IDLE_VALUE != -1 && IDLE_VALUE != digitalRead(INPUT_STOP)) {
    digitalWrite(LED_RED, HIGH);
  } else {
    digitalWrite(LED_RED, LOW);
  }

  bool nono_out = false;
  if (digitalRead(BUTTON_K2) == LOW) {
    if (IDLE_VALUE != -1 && 
        (IDLE_VALUE != digitalRead(INPUT_START) ||
         IDLE_VALUE != digitalRead(INPUT_STOP))) {
      // do not arm, sensors are not idle
      nono_out = true;
      mode = MODE_RESET; // long press gets us to reset state
    } else if (arm_long_pressed > 30) {
      mode = MODE_RESET; // long press gets us to reset state
    } else {
      mode = MODE_ARMED; // short press gets us to ARMED state
      arm_long_pressed++;  
    }    
    manual_override = false;
  } else {
    arm_long_pressed = 0;
  }
  if (digitalRead(BUTTON_K1) == LOW) {
    if (start_stop_pressed == 0) {
      // manual start-stop, but set "manual override" flag
      manual_override = true;
      if (mode == MODE_TICKING) {
        mode = MODE_DONE;
        t_stop = millis();
      } else {
        mode = MODE_TICKING;
        t_start = millis();
      }
    }
    start_stop_pressed = 2;
  } else if (start_stop_pressed) {
    start_stop_pressed--; // debounce timer
  }

  if (nono_out) {
    static uint8_t no[8] = {0x0, 0x54, 0x5C, 0x0}; // " no " 
    display.setSegments(no);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_BLUE, LOW); 
  } else if (mode == MODE_RESET) { 
    // startup, show all dashes
    static uint8_t all_dashes[8] = {0x40, 0x40, 0x40, 0x40}; 
    display.setSegments(all_dashes);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_BLUE, LOW); 
  } else if (mode == MODE_ARMED) {
    // ready to trigger! blink!
    display.showNumberHexEx(((millis() / 128) % 2) ? 0xbbbb : 0xdddd);
    digitalWrite(LED_YELLOW, HIGH);  
    digitalWrite(LED_BLUE, LOW);  
  } else {
    unsigned long show;
    if (mode == MODE_TICKING) {
      show = millis() - t_start;
      digitalWrite(LED_YELLOW, HIGH); 
    } else {
      // timer is stopped      
      show = t_stop - t_start;
      digitalWrite(LED_YELLOW, LOW); 
    }
    digitalWrite(LED_BLUE, manual_override ? LOW : HIGH); 

    if (show <= 9999) {
      display.showNumberDecEx(show, 0b10000000, true); // 1.234 - 1 mS step
    } else if (show <= 99999) { 
      display.showNumberDecEx(show / 10, 0b01000000); // 12.34 - 10 mS step
    } else {
      if (show >= 999999) { show = 999999; };
      display.showNumberDecEx(show / 100, 0b00100000); // 123.4 - 0.1 S step
    };
  }
  delay(1);
}