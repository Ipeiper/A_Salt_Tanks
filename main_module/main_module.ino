//File containing the code to be uploaded to the main esp32 board, also known as the brain
// Currently, this handles controlling the motors and recieving signals using serial from the cam

#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "M2M_Communication.h"

// Wifi network hosted by this board
const int TANK_NUMBER = 1;
String ssidStr = "A_SALT_TANK_"  + String(TANK_NUMBER);
const char* ssid = ssidStr.c_str(); 
const char* password = "123456789";

// Serial link to the cam
// Wiring: cam GPIO14 (TX) -> UART_RX_PIN here, cam GPIO13 (RX) <- UART_TX_PIN here, and GND <-> GND
const int UART_RX_PIN = 16;
const int UART_TX_PIN = 17;
const long UART_BAUD = 9600;   // must match the cam

// stop motors if cam isn't communicating
const unsigned long CAM_TIMEOUT_MS = 500; 

// m2m proximity settings
const bool PROX_ENABLED = true;  // set false to test the tanks with the proximity reaction fully off
const int PROX_ENTER_DBM = -40; // very high rssi signal: react at or above this
const int PROX_EXIT_DBM = -50;   // after a reaction, tank re-arms only once every peer drops below this
const unsigned long PROX_FRESH_MS = 1000; // ignore RSSI signals older than 1s
const bool PROX_STOP_SALT = true; // stopping salt as well
const unsigned long M2M_SEND_MS = 200; // how often RSSI is broadcasted
const unsigned long ONLINE_CHECK_MS = 5000; 

// proximity reaction: stop, back away, resume
const unsigned long REACT_STOP_MS = 200;
const unsigned long REACT_REVERSE_MS = 500; 
const int REACT_POWER = 20; // reaction will always be constant speed 

// DC Motor 1 - Left
const int M1_R_EN = 32; 
const int M1_L_EN = 33; 
const int M1_RPWM = 25; 
const int M1_LPWM = 26; 
 
// DC Motor 2 - Right
const int M2_R_EN = 21; 
const int M2_L_EN = 22; 
const int M2_RPWM = 27; 
const int M2_LPWM = 13; 

// Dispersal Motor 
const int ESC_PIN = 23; 
const int ESC_HZ = 50; 
const int ESC_BITS = 16; 
const int ESC_STOP_US = 1000;  // stop 
const int ESC_RUN_US = 1300;   // adjust for faster dispersal speed 
const unsigned long ESC_ARM_MS = 3000; // how long to wait for setup

// DC Motor 3 - Auger 
const int M3_R_EN = 18; 
const int M3_L_EN = 19; 
const int M3_RPWM = 4; 
const int M3_LPWM = 14; 

bool saltOn = false; // once on, both motors go

// individual key state, need to be global so we don't have to check 
// for the states of the keys being pressed in loop, only when camera
// sends message that the state has changed (pressed or released) 
bool keyW = false; 
bool keyA = false; 
bool keyS = false; 
bool keyD = false; 

//
int motorPower = 20; 

// timing for dispersal spritzing 
const unsigned long SPRAY_INTERVAL = 500; 
bool sprayPhaseOn = 0; 
unsigned long sprayPhaseStart = 0; 

// keep track of when the last valid message was from when the cam arrived
unsigned long lastMsgMs = millis(); 

// for future message to be received from camera
char lineBuf[16];
uint8_t lineLen = 0; 

// m2m state
int myID = -1;
int m2mPeers[M2M_MAX_DEVICES];
int m2mPeerCount = 0;
unsigned long lastOnlineCheck = 0;
unsigned long lastM2MSend = 0; 

// proximity override
bool proxStop = false; 

enum ReactPhase { REACT_IDLE, REACT_STOP, REACT_REVERSE };
ReactPhase reactPhase = REACT_IDLE; 
unsigned long reactStart = 0;
unsigned long reactEnd = 0; 
bool hasReacted = false;
bool proxArmed = true; // false after a reaction until the other tank has actually moved away

// last two movements that actually moved the tank
struct Move { int8_t l; int8_t r; };
Move moveHist[2];
int moveHistCount = 0; 

// reverse plan built when a reaction starts
Move revPlan[2];
int revCount = 0; 
int revStep = -1; 
unsigned long revStepMs = 0; 
const unsigned long REACT_COOLDOWN_MS = 1000;

bool saltActive() {
  return saltOn && !(proxStop && PROX_STOP_SALT);
}

//Function that sets the motor values
void setMotor(int id, int speed) {
  speed = constrain(speed, -255, 255);

  int RPWM, LPWM; 

  if (id == 1) {
    RPWM = M1_RPWM; 
    LPWM = M1_LPWM; 
  } else if (id == 2) {
    RPWM = M2_RPWM; 
    LPWM = M2_LPWM; 
  } else if (id == 3) {
    RPWM = M3_RPWM; 
    LPWM = M3_LPWM; 
  } else {
    return;
  }

  if (speed > 0) {
    analogWrite(LPWM, 0);
    analogWrite(RPWM, speed);
  } else if (speed < 0) {
    analogWrite(RPWM, 0);
    analogWrite(LPWM, abs(speed));
  } else {
    analogWrite(RPWM, 0);
    analogWrite(LPWM, 0);
  }

}

// writes a throttle pulse width in microseconds (us) to the ESC 
void setEsc(int us) {
  uint32_t duty = (uint32_t)us * ((1UL << ESC_BITS) - 1) / (1000000UL / ESC_HZ);
  ledcWrite(ESC_PIN, duty);
}

// turns both salt motors on or off together at their constant speeds
bool previousSaltActive = false;

void updateSalt() {

  bool active = saltActive(); 

  if (active == previousSaltActive) return;

  previousSaltActive = active; 

  if (active) {
    // auger 
    setMotor(3, 50);
    sprayPhaseOn = true; 
    sprayPhaseStart = millis(); 
    setEsc(ESC_RUN_US);

  } else {
    setMotor(3, 0);
    sprayPhaseOn = false; 
    setEsc(ESC_STOP_US);
  }

}

void updateSpray(){
  // spritzing dispersal 

  if (!saltActive()) return; 
  unsigned long now = millis(); 
  if (now - sprayPhaseStart >= SPRAY_INTERVAL){
    sprayPhaseOn = !sprayPhaseOn;
    sprayPhaseStart = now;  
    setEsc(sprayPhaseOn ? ESC_RUN_US : ESC_STOP_US);
  }
}

//Function that updates the drive motors with their new values, to be run whenever things change
void updateDriveMotors() {

  // proximity overrides driver control
  if (reactPhase == REACT_STOP) {
    setMotor(1, 0);
    setMotor(2, 0);
    return; 
  }

  if (reactPhase == REACT_REVERSE) {
    int rs = map(REACT_POWER, 0, 100, 0, 255);

    // negate original movements to go backwards
    setMotor(1, -revPlan[revStep].l * rs);
    setMotor(2, -revPlan[revStep].r * rs);
    return; 
  }
  int speed = map(motorPower, 0, 100, 0, 255);

  int leftSpeed = 0; 
  int rightSpeed = 0;

  if (keyW) {
    Serial.println("up");
    leftSpeed += speed; 
    rightSpeed += speed; 
  }

  if (keyS) {
    Serial.println("down");
    leftSpeed -= speed;
    rightSpeed -= speed; 
  }

  if (keyA) {
    Serial.println("left");
    leftSpeed -= speed; 
    rightSpeed += speed; 
  }

  if (keyD) {
    Serial.println("right");
    leftSpeed += speed; 
    rightSpeed -= speed; 
  }

  leftSpeed = constrain(leftSpeed, -255, 255);
  rightSpeed = constrain(rightSpeed, -255, 255);

  setMotor(1, leftSpeed);
  setMotor(2, rightSpeed);

}

// remember a movement, skipping ones with no net travel (a + d, w + s)
void recordMove(bool w, bool a, bool s, bool d) {
  int l = constrain((w ? 1 : 0) - (s ? 1 : 0) - (a ? 1 : 0) + (d ? 1 : 0), -1, 1);
  int r = constrain((w ? 1 : 0) - (s ? 1 : 0) + (a ? 1 : 0) - (d ? 1 : 0), -1, 1);
  if (l == 0 && r == 0) return;

  // ignore if identicla to newest entry 
  if (moveHistCount > 0 && moveHist[moveHistCount - 1].l == l && moveHist[moveHistCount -1].r == r) return;

  moveHist[0] = {(int8_t)l, (int8_t)r};
  moveHistCount = 1;
}

// sets new state and only touches motors if there's been a change 
void applyState(bool w, bool a, bool s, bool d, int power, bool salt) {
  // salt separate from drive motors 
  // if theres a difference between received state and current state
  if (salt != saltOn) {
    saltOn = salt; 
    updateSalt();
  }
  
  if (w == keyW && a == keyA && s == keyS && d == keyD && power == motorPower) return; 

  keyW = w; 
  keyA = a; 
  keyS = s; 
  keyD = d; 
  motorPower = power; 

  if (reactPhase == REACT_IDLE) recordMove(w, a, s, d);

  Serial.printf("W%d A%d S%d D%d power %d\n", keyW, keyA, keyS, keyD, motorPower);
  updateDriveMotors(); 
}

// proximity override 
void setProxStop(bool stop) {
  if (stop == proxStop) return; // if no change, do nothing
  proxStop = stop; 
  updateDriveMotors(); // stops motors or resumes 
  updateSalt(); // stop salt too 
}

void endReaction() {
  reactPhase = REACT_IDLE;
  reactEnd = millis(); 
  hasReacted = true; 
  setProxStop(false); // resumes drive from current key state + salt
}

void startReaction(unsigned long now) {
  // newest movement is undone first 
  revCount = moveHistCount; 
  for (int i = 0; i < revCount; i++) {
    revPlan[i] = moveHist[moveHistCount - 1 - i];
  }

  revStep = -1; 
  revStepMs = revCount > 0 ? REACT_REVERSE_MS / revCount : 0;

  reactPhase = REACT_STOP;
  reactStart = now;
  proxArmed = false;
  setProxStop(true);
}

// call proximity check every loop 
void updateProximity() {
  if (!PROX_ENABLED) return;
  if (myID < 0) return; //invalid id
  unsigned long now = millis();

  if (reactPhase == REACT_IDLE){
    if (hasReacted && (now - reactEnd) < REACT_COOLDOWN_MS) return;

    bool closeNow = false;  // some peer is at/above the enter threshold
    bool clearNow = true;   // every fresh peer is below the exit threshold
    for (int id = 0; id < nowDeviceCount(); id++) {
      if (id == myID) continue;
      if (!nowIsFresh(id, PROX_FRESH_MS)) continue; // don't count stale readings
      int rssi = nowGetRSSI(id);
      if (rssi >= PROX_ENTER_DBM) closeNow = true;
      if (rssi >= PROX_EXIT_DBM) clearNow = false;
    }

    // re-arm only after the other tank has really moved away. Without this, two tanks
    // sitting near each other re-trigger every cooldown and never get to drive
    if (clearNow) proxArmed = true;

    if (closeNow && proxArmed) startReaction(now);
    return;
  }

  if (reactPhase == REACT_STOP) {
    if (now - reactStart >= REACT_STOP_MS) {
      if (revCount == 0) { endReaction(); return; }

      reactPhase = REACT_REVERSE;
      reactStart = now; 
      revStep = 0; 
      updateDriveMotors(); 
    }

    return; 
  }

  // react reverse
  int step = (now - reactStart) / revStepMs; 
  if (step >= revCount){
    endReaction(); 
  } else if (step != revStep) {
    revStep = step; 
    updateDriveMotors(); 
  }  
}

// m2m send

void sendM2M() {
  if (myID < 0 || m2mPeerCount == 0) return;
  unsigned long now = millis();
  if (now - lastM2MSend < M2M_SEND_MS) return; 
  lastM2MSend = now; 

  nowUpdate(myID,
  keyW ? motorPower : 0,
  keyA ? motorPower : 0,
  keyS ? motorPower : 0,
  keyD ? motorPower : 0,
  saltOn ? 1 : 0,
  m2mPeers, m2mPeerCount);
}

// handle that line from the camera EX: "1000050"
void handleLine(const char* line) {
  //check for valid length 
  if (strlen(line) != 8) return; 

  for (int i = 0; i < 4; i++) {
    if (line[i] != '0' && line[i] != '1') return; 
  }

  for (int i = 4; i < 7; i++) {
    if (line[i] < '0' || line[i] > '9') return; 
  }

  // avoided any invalid values, now set them to power and wasd
  // ASCII subtraction 
  
  // salt character is either 0 or 1
  if(line[7] != '0' && line[7] != '1') return; 

  // get power
  int power = (line[4] - '0') * 100 + (line[5] - '0') * 10 + (line[6] - '0'); 
  power = constrain(power, 0, 100);

  lastMsgMs = millis(); 

  // get and apply wasd + apply power 
  applyState(line[0] == '1', line[1] == '1', line[2] == '1', line[3] == '1', power, line[7] == '1');
}

// process line received from camera 
void readCam() {
  while (Serial2.available()) {
    char c = Serial2.read(); 

    // the end of a line 
    if (c == '\n') {
      lineBuf[lineLen] = '\0';
      handleLine(lineBuf);
      lineLen = 0; 
    } 

    // the start of a line 
    else if( c!= '\r') {
      if (lineLen < sizeof(lineBuf) - 1) {
        lineBuf[lineLen++] = c; 
      } else {
        lineLen = 0; // way too long, ignore line 
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
  //Open Serial port for cam & main communication
  Serial2.begin(UART_BAUD, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);
  // Configure motor driver pins
  pinMode(M1_R_EN, OUTPUT);
  pinMode(M1_L_EN, OUTPUT);
  pinMode(M1_RPWM, OUTPUT);
  pinMode(M1_LPWM, OUTPUT);

  pinMode(M2_R_EN, OUTPUT);
  pinMode(M2_L_EN, OUTPUT);
  pinMode(M2_RPWM, OUTPUT);
  pinMode(M2_LPWM, OUTPUT);

  // Enable both motor drivers
  digitalWrite(M1_R_EN, HIGH);
  digitalWrite(M1_L_EN, HIGH);

  digitalWrite(M2_R_EN, HIGH);
  digitalWrite(M2_L_EN, HIGH);

  //set Motor speed
  setMotor(1, 0);
  setMotor(2, 0);

  // salt motors intialization

  // auger 
  pinMode(M3_R_EN, OUTPUT);
  pinMode(M3_L_EN, OUTPUT);
  pinMode(M3_RPWM, OUTPUT);
  pinMode(M3_LPWM, OUTPUT);
  digitalWrite(M3_R_EN, HIGH);
  digitalWrite(M3_L_EN, HIGH);
  setMotor(3, 0);

  // salt dispersal
  ledcAttach(ESC_PIN, ESC_HZ, ESC_BITS);
  setEsc(ESC_STOP_US);
  delay(ESC_ARM_MS);

  // host wifi so cam can join it 
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password, 6);
  Serial.println("");
  Serial.print("WiFi network up. AP IP address: ");
  Serial.println(WiFi.softAPIP());

  //M2M setup
  myID = nowSetup();
  if (myID >= 0) {
    Serial.print("M2M ready, my ID = ");
    Serial.println(myID);
    for (int i = 0; i < nowDeviceCount(); i++) {
      if (i != myID) {
        m2mPeers[m2mPeerCount++] = i;
      }
    }
  }
}
  
void loop(){
  readCam(); 
  updateSpray(); 
  
  // failsafe 
  if (millis() - lastMsgMs > CAM_TIMEOUT_MS) {
    applyState(false, false, false, false, motorPower, false);
  }
  //in the order of W, A, S, D, Augar, Spreader
  sendM2M(); 
  updateProximity(); 

  static unsigned long lastPrint = 0;
  if (millis() - lastPrint > 500) {
    lastPrint = millis();
    // RSSI of every peer we've actually heard from recently (not just "the first other ID")
    Serial.printf("[prox] me=%d armed=%d phase=%d |", myID, proxArmed, (int)reactPhase);
    bool anyPeer = false;
    for (int id = 0; id < nowDeviceCount(); id++) {
      if (id == myID || !nowIsFresh(id, PROX_FRESH_MS)) continue;
      Serial.printf(" id%d=%d dBm", id, nowGetRSSI(id));
      anyPeer = true;
    }
    if (!anyPeer) Serial.print(" no peers heard");
    Serial.println();
  }
}
