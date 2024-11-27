#include <U8g2lib.h>
#include <math.h>
#include <FreqMeasure.h>

// Initialize display with a single font for efficiency
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, -1, A5, A4);

uint16_t capVoltage = 0, setVoltage = 0; 
uint16_t frequency = 127; 

const uint8_t potentiometer = A0, receiverIR = A1;
const uint8_t buttonPin = 7, bleedPin = 9, dischargePin = 10, chargePin = 11, solenoidPin = 12, indicatorLED = 13;
const uint8_t debounce = 20, holdTime = 2000;

bool mode = false;

#define AVG_COUNT 5  // Number of recent measurements to average
float recentFreqs[AVG_COUNT] = {0};
uint8_t freqIndex = 0;
bool freqBufferFull = false;

#define centreX(text) ((128 - u8g2.getStrWidth(text)) / 2)

void setup() {
  FreqMeasure.begin();

  pinMode(bleedPin, OUTPUT);
  pinMode(buttonPin, INPUT);
  pinMode(chargePin, OUTPUT);
  pinMode(dischargePin, OUTPUT);
  pinMode(indicatorLED, OUTPUT);
  pinMode(solenoidPin, OUTPUT);
  
  digitalWrite(buttonPin, HIGH);
  digitalWrite(indicatorLED, LOW);
  
  u8g2.begin();
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_tr);  
  u8g2.setCursor(30, 20);  
  u8g2.print(F("James Bray's"));  
  u8g2.setCursor(1, 40);  
  u8g2.setFont(u8g2_font_profont17_tr);
  u8g2.print(F("Marble Machine"));  
  u8g2.setCursor(34, 60);  
  u8g2.setFont(u8g2_font_profont10_tr);  
  u8g2.print(F("2024 11A_EST1"));  
  u8g2.sendBuffer();  
  delay(3000);  
  u8g2.clearBuffer();  
}

void drawHeader() {
  u8g2.setFont(u8g2_font_profont10_tr);
  u8g2.drawLine(0, 12, 128, 12);
  u8g2.setCursor(0, 10);
  u8g2.print(mode ? F("Automatic Mode") : F("Manual Mode"));
  u8g2.setCursor(100, 10);
  u8g2.print(frequency);
}

void charging() {
  digitalWrite(chargePin, HIGH);
  u8g2.setFont(u8g2_font_profont12_tr); 
  u8g2.setCursor(centreX("Set Voltage: 000 V"), 25);
  u8g2.print(F("Set Voltage: "));
  u8g2.print(setVoltage);  
  u8g2.print(F(" V"));

  u8g2.setCursor(centreX("Cap Voltage: 000 V"), 40);
  u8g2.print(F("Cap Voltage: "));
  
  if (capVoltage < 50) {
    u8g2.print(F("<50 V"));
  } else {
    u8g2.print(capVoltage);  
    u8g2.print(F(" V"));
  }

  u8g2.setBitmapMode(1);
  u8g2.drawFrame(12, 44, 104, 18);  
  u8g2.drawBox(14, 46, (capVoltage * 100 / setVoltage), 14);  
}

void discharge() {
  for (int8_t i = 3; i > 0; i--) {
    u8g2.clearBuffer();
    drawHeader();
    u8g2.setCursor(20, 25);
    u8g2.setFont(u8g2_font_profont12_tr);
    u8g2.print(F("Discharging in:"));
    u8g2.setCursor(56, 50);
    u8g2.setFont(u8g2_font_profont29_tr);
    u8g2.print(i);
    u8g2.sendBuffer();
    delay(1000);  
  }
  u8g2.clearBuffer();
  drawHeader();
  u8g2.setCursor(16, 42);
  u8g2.setFont(u8g2_font_profont17_tr);
  u8g2.print(F("DISCHARGING"));
  u8g2.sendBuffer();
  
  digitalWrite(bleedPin, HIGH);
  digitalWrite(indicatorLED, HIGH);
  delay(5000);
  digitalWrite(bleedPin, LOW);
  digitalWrite(indicatorLED, LOW);
}

void manual() {
  digitalWrite(chargePin, LOW);
  u8g2.clearBuffer();
  mode = false;
  drawHeader();
  u8g2.setFont(u8g2_font_profont12_tr);
  u8g2.setCursor(centreX("Press the button to"), 26);
  u8g2.print(F("Press the button to"));
  u8g2.setCursor(centreX("manually discharge."), 38);
  u8g2.print(F("manually discharge."));
  u8g2.sendBuffer();

  while (digitalRead(buttonPin) == HIGH);
  delay(debounce);

  if (digitalRead(buttonPin) == LOW) {
    unsigned long startTime = millis();
    while (true) {
      while (digitalRead(buttonPin) == LOW) {
        if (millis() - startTime > 5000) {
          return;
        }
      }
      delay(debounce);
      if (digitalRead(buttonPin) == HIGH) {
        discharge();
        break;
      }
    }
  }
}

void automatic() {
  digitalWrite(chargePin, LOW);
  discharge();
}

void checkButton() {
  static enum { IDLE, PRESSED, HELD } buttonState = IDLE;
  int b = digitalRead(buttonPin);
  static int blast = 0;
  static unsigned long bdown, bup;

  switch (buttonState) {
    case IDLE:
      if (b == HIGH && (millis() - bup) > debounce) {
        bdown = millis();
        buttonState = PRESSED;
      }
      break;

    case PRESSED:
      if (b == HIGH && (millis() - bdown) >= holdTime) {
        manual();
        buttonState = HELD;
      } else if (b == LOW) {
        if ((millis() - bdown) > debounce) {
          mode = !mode;
        }
        bup = millis();
        buttonState = IDLE;
      }
      break;

    case HELD:
      if (b == LOW) {
        bup = millis();
        buttonState = IDLE;
      }
      break;
  }

  blast = b;
}

void updateFrequency() {
  static float sum = 0;

  if (FreqMeasure.available()) {
    float period = FreqMeasure.read();
    float currentFreq = FreqMeasure.countToFrequency(period);

    sum -= recentFreqs[freqIndex];
    recentFreqs[freqIndex] = currentFreq;
    sum += currentFreq;

    freqIndex = (freqIndex + 1) % AVG_COUNT;
    if (freqIndex == 0) freqBufferFull = true;

    if (freqBufferFull) {
      float averageFreq = sum / AVG_COUNT;

      if (currentFreq < averageFreq * 0.5) {
        delay(1000);  
      } else {
        frequency = averageFreq;  
      }
    } else {
      frequency = sum / (freqIndex + 1);
    }
  }
}

void loop() {
  static float f;
  delay(10);
  u8g2.clearBuffer();

  updateFrequency();
  checkButton();
  drawHeader();

  setVoltage = map(analogRead(potentiometer), 10, 1013, 20, 80) * 5;  
  capVoltage = (uint16_t)(((2 * ((-1.4647 * frequency) + 1105.3)) + 5) / 10) * 5;
  
  if (setVoltage > capVoltage) {
    charging(); 
  } else {
    digitalWrite(chargePin, LOW);
    if (mode == true) {
      automatic();
    }
  }
  
  u8g2.sendBuffer();
}
