#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

// Initializare PCA9685
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver();

// Configurare servos
#define SERVOMIN  150
#define SERVOMAX  600
#define SERVO_FREQ 50

int servoChannels[6] = {0, 1, 2, 3, 4, 5};
int buttonPins[6] = {2, 3, 18, 19, 22, 23}; // Pin 22 si 23 (fara intreruperi, se citesc in loop)

volatile bool activeMole[6] = {0};
volatile bool buttonPressed[6] = {false};
unsigned long lastButtonTime[6] = {0};
int lastState56[2] = {HIGH, HIGH}; // Pentru polling butoane 5 si 6
unsigned long moleStart = 0;
int moleDuration = 3000;
int currentStage = 1;

unsigned long gameStart = 0;
int remainingTime = 60;
volatile int score = 0;
bool gameStarted = false;
unsigned long prepStart = 0;

//7-segments
int segPins[7] = {30, 31, 32, 33, 34, 35, 36};
int td1 = 37, td2 = 38;
int sd1 = 39, sd2 = 40;

volatile int dispTime = 5;
volatile int dispScore = 0;

byte numbers[10][7] = {
  {1,1,1,1,1,1,0}, // 0
  {0,1,1,0,0,0,0}, // 1
  {1,1,0,1,1,0,1}, // 2
  {1,1,1,1,0,0,1}, // 3
  {0,1,1,0,0,1,1}, // 4
  {1,0,1,1,0,1,1}, // 5
  {1,0,1,1,1,1,1}, // 6
  {1,1,1,0,0,0,0}, // 7
  {1,1,1,1,1,1,1}, // 8
  {1,1,1,1,0,1,1}  // 9
};

void setServoAngle(int channel, int angle) {
  int pulse = map(angle, 0, 180, SERVOMIN, SERVOMAX);
  pwm.setPWM(channel, 0, pulse);
}

//timer2 ISR pentru multiplexare display
ISR(TIMER2_COMPA_vect){
  static byte phase = 0;
  
  digitalWrite(td1, HIGH);
  digitalWrite(td2, HIGH);
  digitalWrite(sd1, HIGH);
  digitalWrite(sd2, HIGH);
  
  for(int i = 0; i < 7; i++){
    digitalWrite(segPins[i], LOW);
  }
  
  int digitValue;
  byte* seg;

  switch(phase){
    case 0:
      digitValue = dispTime / 10;
      seg = numbers[digitValue];
      digitalWrite(td1, LOW);
      break;
    case 1:
      digitValue = dispTime % 10;
      seg = numbers[digitValue];
      digitalWrite(td2, LOW);
      break;
    case 2:
      digitValue = dispScore / 10;
      seg = numbers[digitValue];
      digitalWrite(sd1, LOW);
      break;
    case 3:
      digitValue = dispScore % 10;
      seg = numbers[digitValue];
      digitalWrite(sd2, LOW);
      break;
  }

  for(int i = 0; i < 7; i++){
    digitalWrite(segPins[i], seg[i]);
  }

  phase = (phase + 1) & 3;
}

//isr buttons - DOAR pentru butoanele 1-4
void btn0(){ 
  if(digitalRead(buttonPins[0]) == LOW && activeMole[0]) {
    unsigned long now = millis();
    if(now - lastButtonTime[0] > 50) {
      buttonPressed[0] = true;
      lastButtonTime[0] = now;
    }
  }
}
void btn1(){ 
  if(digitalRead(buttonPins[1]) == LOW && activeMole[1]) {
    unsigned long now = millis();
    if(now - lastButtonTime[1] > 50) {
      buttonPressed[1] = true;
      lastButtonTime[1] = now;
    }
  }
}
void btn2(){ 
  if(digitalRead(buttonPins[2]) == LOW && activeMole[2]) {
    unsigned long now = millis();
    if(now - lastButtonTime[2] > 50) {
      buttonPressed[2] = true;
      lastButtonTime[2] = now;
    }
  }
}
void btn3(){ 
  if(digitalRead(buttonPins[3]) == LOW && activeMole[3]) {
    unsigned long now = millis();
    if(now - lastButtonTime[3] > 50) {
      buttonPressed[3] = true;
      lastButtonTime[3] = now;
    }
  }
}
// btn4 si btn5 NU exista - butoanele 5 si 6 se citesc direct in loop (polling)

void setup(){
  Serial.begin(9600);
  Serial.println("Whack-a-Mole Start!");
  Serial.println("I2C pe pinii SDA/SCL de sus (langa AREF)");

  // Initializare PCA9685
  // Conecteaza la pinii SDA/SCL de SUS (langa AREF)
  // Nu e nevoie de cod special - Wire foloseste automat ambele seturi!
  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);
  delay(10);

  // Setare pozitie initiala servos
  for(int i = 0; i < 6; i++){
    setServoAngle(servoChannels[i], 0);
  }

  // Configurare butoane
  for(int i = 0; i < 6; i++){
    pinMode(buttonPins[i], INPUT_PULLUP);
  }

  // Atasare intreruperi DOAR pentru butoanele 1-4
  attachInterrupt(digitalPinToInterrupt(buttonPins[0]), btn0, FALLING); // Pin 2
  attachInterrupt(digitalPinToInterrupt(buttonPins[1]), btn1, FALLING); // Pin 3
  attachInterrupt(digitalPinToInterrupt(buttonPins[2]), btn2, FALLING); // Pin 18
  attachInterrupt(digitalPinToInterrupt(buttonPins[3]), btn3, FALLING); // Pin 19
  // Butoanele 5 si 6 (pin 22, 23) NU au intreruperi - se citesc in loop!

  // Configurare 7-segments
  for(int i = 0; i < 7; i++){
    pinMode(segPins[i], OUTPUT);
  }
  pinMode(td1, OUTPUT);
  pinMode(td2, OUTPUT);
  pinMode(sd1, OUTPUT);
  pinMode(sd2, OUTPUT);

  // Configurare Timer2
  cli();
  TCCR2A = 0;
  TCCR2B = 0;
  TCNT2 = 0;
  OCR2A = 249;
  TCCR2A |= (1 << WGM21);
  TCCR2B |= (1 << CS22);
  TIMSK2 |= (1 << OCIE2A);
  sei();

  prepStart = millis();
  
  Serial.println("Setup complet!");
  Serial.println("Butoane cu intreruperi: 2, 3, 18, 19");
  Serial.println("Butoane polling: 22, 23");
  Serial.println("I2C: pin 20 (SDA) si 21 (SCL)");
}

void loop(){
  unsigned long now = millis();
  
  // Faza de pregatire - 5 secunde countdown
  if(!gameStarted){
    int prepTime = 5 - (now - prepStart) / 1000;
    if(prepTime < 0) prepTime = 0;
    
    noInterrupts();
    dispTime = prepTime;
    dispScore = 0;
    interrupts();
    
    if(prepTime == 0 && (now - prepStart) >= 5000){
      gameStarted = true;
      gameStart = millis();
      Serial.println("Game Started!");
      delay(100);
      spawnMoles();
    }
    return;
  }
  
  // Joc activ
  remainingTime = 60 - (now - gameStart) / 1000;
  if(remainingTime < 0) remainingTime = 0;
  
  // Citire butoane 5 si 6 (polling - fara intreruperi)
  // Buton 5 (pin 22)
  int state5 = digitalRead(buttonPins[4]);
  if(lastState56[0] == HIGH && state5 == LOW && activeMole[4]) {
    if(now - lastButtonTime[4] > 50) {
      buttonPressed[4] = true;
      lastButtonTime[4] = now;
    }
  }
  lastState56[0] = state5;
  
  // Buton 6 (pin 23)
  int state6 = digitalRead(buttonPins[5]);
  if(lastState56[1] == HIGH && state6 == LOW && activeMole[5]) {
    if(now - lastButtonTime[5] > 50) {
      buttonPressed[5] = true;
      lastButtonTime[5] = now;
    }
  }
  lastState56[1] = state6;
  
  // Proceseaza butoanele apasate
  for(int i = 0; i < 6; i++){
    if(buttonPressed[i]){
      buttonPressed[i] = false;
      setServoAngle(servoChannels[i], 0);
      activeMole[i] = false;
      
      // Adauga puncte
      int points = 0;
      switch(currentStage){
        case 1: points = 1; break;
        case 2: points = 2; break;
        case 3: points = 3; break;
      }
      score = (score + points) % 100;
      
      Serial.print("Hit Buton ");
      Serial.print(i + 1);
      Serial.print("! Score: ");
      Serial.println(score);
    }
  }
  
  // Actualizeaza display-urile
  noInterrupts();
  dispTime = remainingTime;
  dispScore = score;
  interrupts();
  
  // Determinare etapa
  if(remainingTime > 40){
    currentStage = 1;
    moleDuration = 3000;
  }else if(remainingTime > 20){
    currentStage = 2;
    moleDuration = 2000;
  }else if(remainingTime > 0){
    currentStage = 3;
    moleDuration = 1000;
  }

  // Spawn moles
  if(remainingTime > 0 && (now - moleStart >= moleDuration)){
    lowerAll();
    delay(200);
    spawnMoles();
  }

  // Joc terminat
  if(remainingTime <= 0){
    lowerAll();
    Serial.print("Game Over! Final Score: ");
    Serial.println(score);
    while(1);
  }
}

void spawnMoles(){
  int n = random(1, 4);
  for(int i = 0; i < n; i++){
    int m;
    do{
      m = random(0, 6);
    }while(activeMole[m]);
    activeMole[m] = true;
    setServoAngle(servoChannels[m], 90);
  }
  moleStart = millis();
}

void lowerAll(){
  for(int i = 0; i < 6; i++){
    setServoAngle(servoChannels[i], 0);
    activeMole[i] = false;
  }
}