#include <EEPROM.h>

// pins
const int buttonPins[3] = {2, 3, 4};
const int ledPins[3] = {9, 10, 11};
const int buzzerPin = 8;
const int noteFreq[3] = {262, 330, 392};

// settings
const int MAX_LEVEL = 10;
const int MAX_SEQ = 12;
const unsigned long DEBOUNCE_TIME = 30;
const unsigned long NOTE_GAP = 100;
const unsigned long ERROR_TIME = 900;
const unsigned long FLASH_TIME = 150;
const int SAVE_ADDR = 0;
const int SAVE_KEY = 0xB5AC;

// data saved in EEPROM
struct SaveData {
  int key;
  byte bestLevel;
  byte checkVal;
};

enum GameState { PLAYBACK, INPUT_PHASE, ERROR_FLASH };
GameState state;

byte sequence[MAX_SEQ];
int seqLength = 0;
int level = 1;
int highScore = 0;
int pos = 0;            // which note we are on
bool noteOn = false;
bool readyForPress = false;
unsigned long timer = 0;

// for debounce
bool lastReading[3] = {false, false, false};
bool btnState[3] = {false, false, false};
unsigned long lastChangeTime[3] = {0, 0, 0};

// ----------- EEPROM --------------

void loadHighScore() {
  SaveData data;
  EEPROM.get(SAVE_ADDR, data);

  // check if saved data is valid
  if (data.key == SAVE_KEY && data.bestLevel <= MAX_LEVEL && data.checkVal == (data.bestLevel ^ 0xA5)) {
    highScore = data.bestLevel;
  } else {
    // bad or empty data, reset to 0
    highScore = 0;
    SaveData fresh = {SAVE_KEY, 0, 0xA5};
    EEPROM.put(SAVE_ADDR, fresh);
  }
}

void updateHighScore(int reached) {
  // only save if it beats the old record
  if (reached > highScore) {
    highScore = reached;
    SaveData data = {SAVE_KEY, (byte)reached, (byte)(reached ^ 0xA5)};
    EEPROM.put(SAVE_ADDR, data);
  }
}

// --------------- game --------------

void generateSequence() {
  level = 1;
  seqLength = 3;
  for (int i = 0; i < seqLength; i++) {
    sequence[i] = random(3);
  }
}

void startPlayback() {
  pos = 0;
  noteOn = false;
  timer = millis();
  state = PLAYBACK;
}

unsigned long getToneTime() {
  long t = 400 - 20 * (level - 1);
  if (t < 200) t = 200;
  return t;
}

void playSequence(unsigned long now) {
  if (noteOn) {
    // turn note off after tone time
    if (now - timer >= getToneTime()) {
      digitalWrite(ledPins[sequence[pos]], LOW);
      noTone(buzzerPin);
      noteOn = false;
      pos++;
      timer = now;
    }
  } else {
    // wait for the gap then play next note
    if (now - timer >= NOTE_GAP) {
      if (pos >= seqLength) {
        // done playing, player's turn
        pos = 0;
        readyForPress = false;
        state = INPUT_PHASE;
        return;
      }
      digitalWrite(ledPins[sequence[pos]], HIGH);
      tone(buzzerPin, noteFreq[sequence[pos]]);
      noteOn = true;
      timer = now;
    }
  }
}

// returns button number, -1 if nothing, -2 if more than one pressed
int readUserInput(unsigned long now) {
  int pressedCount = 0;
  int pressedBtn = -1;

  for (int i = 0; i < 3; i++) {
    bool reading = (digitalRead(buttonPins[i]) == LOW);
    if (reading != lastReading[i]) {
      lastReading[i] = reading;
      lastChangeTime[i] = now;
    }
    if (now - lastChangeTime[i] >= DEBOUNCE_TIME) {
      btnState[i] = reading;
    }
    if (btnState[i]) {
      pressedCount++;
      pressedBtn = i;
    }
  }

  if (pressedCount == 0) {
    readyForPress = true;   // everything released
    return -1;
  }
  if (pressedCount > 1) {
    return -2;
  }
  if (!readyForPress) {
    return -1;        // still holding the same button
  }
  readyForPress = false;
  return pressedBtn;
}

void evaluate(int input, unsigned long now) {
  if (input == -1) return;

  // wrong button or two at once
  if (input == -2 || input != sequence[pos]) {
    updateHighScore(level);
    tone(buzzerPin, 120, ERROR_TIME);
    timer = now;
    state = ERROR_FLASH;
    return;
  }

  pos++;
  if (pos < seqLength) return;

  // finished the whole sequence
  if (level == MAX_LEVEL) {
    updateHighScore(level);
    generateSequence();
  } else if (seqLength < MAX_SEQ) {
    level++;
    sequence[seqLength] = random(3);
    seqLength++;
  }
  startPlayback();
}

void setLeds(bool on) {
  for (int i = 0; i < 3; i++) {
    digitalWrite(ledPins[i], on);
  }
}

// ------------ main -------------

void setup() {
  for (int i = 0; i < 3; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
    pinMode(ledPins[i], OUTPUT);
  }
  pinMode(buzzerPin, OUTPUT);

  randomSeed(analogRead(A0));
  loadHighScore();
  generateSequence();
  startPlayback();
}

void loop() {
  unsigned long now = millis();
  int input = readUserInput(now);

  if (state == PLAYBACK) {
    playSequence(now);
  } 
  else if (state == INPUT_PHASE) {
    evaluate(input, now);
  } 
  else if (state == ERROR_FLASH) {
    // blink all leds
    bool on = ((now - timer) / FLASH_TIME) % 2 == 0;
    setLeds(on);
    if (now - timer >= ERROR_TIME) {
      setLeds(false);
      generateSequence();
      startPlayback();
    }
  }
}