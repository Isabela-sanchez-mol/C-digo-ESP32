#include <Keypad.h>
#include <BleCombo.h>

const int buttonEnterPin = 27;
const int buttonDeletePin = 22;
const int buttonLeftPin = 26;
const int buttonRightPin = 23;
const int button4Pin = 14;  
const int button5Pin = 25;  

BleCombo bleCombo;

const uint8_t ROWS = 4;
const uint8_t COLS = 4;

char keys[ROWS][COLS] = {
  { '1', '2', '3', '3' },
  { '4', '5', '6', '6' },
  { '7', '8', '9', '9' },
  { '.', '0', '.', '.' }
};

uint8_t rowPins[ROWS] = { 21, 19, 18, 5 };
uint8_t colPins[COLS] = { 17, 16, 4, 2 };

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

void setup() {
  Serial.begin(4800);

  pinMode(buttonEnterPin, INPUT_PULLUP);
  pinMode(buttonDeletePin, INPUT_PULLUP);
  pinMode(buttonLeftPin, INPUT_PULLUP);
  pinMode(buttonRightPin, INPUT_PULLUP);
  pinMode(button4Pin, INPUT_PULLUP);
  pinMode(button5Pin, INPUT_PULLUP);
  bleCombo.begin();
  
  Serial.println("Sistema Iniciado");
}

void loop() {
  if (bleCombo.isConnected()) {
    char key = keypad.getKey();

    if (key) {
      if (key >= '0' && key <= '9') {
        bleCombo.print(key);
        delay(50);
      }
    }

    if (digitalRead(buttonEnterPin) == LOW) {
      bleCombo.write(KEY_RETURN);
      delay(200);
    }

    if (digitalRead(buttonDeletePin) == LOW) {
      bleCombo.write(KEY_BACKSPACE);
      delay(200);
    }

    if (digitalRead(buttonLeftPin) == LOW) {
      bleCombo.write(KEY_LEFT_ARROW);
      delay(200);
    }

    if (digitalRead(buttonRightPin) == LOW) {
      bleCombo.write(KEY_RIGHT_ARROW);
      delay(200);
    }

    if (digitalRead(button4Pin) == LOW) {
      Serial.println("Respuesta Correcta");
      bleCombo.print("CORRECTO"); 
      delay(200);
    }

    if (digitalRead(button5Pin) == LOW) {
      Serial.println("Respuesta Incorrecta");
      bleCombo.print("INCORRECTO");
      delay(200);
    }

    delay(10);
  } 
  else {
    static bool waitingMessageShown = false;
    if (!waitingMessageShown) {
      Serial.println("Esperando conexión...");
      waitingMessageShown = true;
    }
    delay(1000);
  }
}


