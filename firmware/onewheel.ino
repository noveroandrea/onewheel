enum Direction : byte {
  FRONT = 0,
  BACK  = 1
};

byte prev = FRONT;
bool forward = true;
const int buflen=500;
float analogreadbuffer[buflen];
int indexbuf=0;
unsigned long timerstart = 0;
bool timerrunning = false;
unsigned long timerstart2 = 0;
bool timerrunning2 = false;
bool brake;
float mid=2.5;
void setup() {
  analogReadResolution(12);   // 12-bit ADC (0–4095)
  analogWriteResolution(10);  // 10-bit DAC (0–1023)
  pinMode(1, OUTPUT);         // => Reverse line
  pinMode(2, OUTPUT);         // => Brake line
  for (int i = 0; i < buflen; i++) {
    analogreadbuffer[i]=mid;
  }
  // Optional serial start
  Serial.begin(9600);
}

void loop() {
  int raw = analogRead(A6);
  float voltage = raw * (3.3 / 4095.0);  // Convert to voltage (0–3.3V)
  float outVolt = 0.0;
  Serial.print(voltage);
  Serial.print(" || ");
  if(indexbuf>=buflen){   // wrap BEFORE writing: indexbuf is buflen here
    indexbuf=0;
  }
  analogreadbuffer[indexbuf]=voltage;
  float sum=0;
  for (int i = 0; i < buflen; i++) {
    sum += analogreadbuffer[i];
  }
  float avg = sum / buflen;

  // Update speed
  voltage = avg;

  Serial.print("avg=");
  Serial.print(avg);
  Serial.print("  ||  ");

  Serial.print(" result=");
  Serial.print(voltage);
  Serial.print("  ||  ");
  if(voltage>(mid-0.1) && voltage<(mid+0.1)){
    voltage=mid;
  }


  if (timerrunning && millis() - timerstart > 2000) {
    if(Serial){
      Serial.print("timer elapsed! ||");
    }
    timerrunning = false;
    timerstart2=millis();
    timerrunning2= true;
    if (voltage < mid) {
      prev = BACK;
    } else {
      prev = FRONT;
    }
  }

  if (voltage < mid) {  // back
    if (prev == FRONT) {
      for (int i = 0; i < buflen; i++) {
        analogreadbuffer[i]=mid;
      }
      if(Serial){Serial.print("before was front,start timer  ||");}
      outVolt = 0;
      forward=false;
      brake = true;
      if(timerrunning==false){
        timerstart = millis();
        timerrunning = true;
      }
    } else {
      brake = 0;
      if(timerrunning2 && millis()-timerstart2<700){
        outVolt=0;
        Serial.print("1s to set back");
      }
      else{
        outVolt = constrain((mid - voltage) * 6, 0.0, 3.3);
        timerrunning2=false;
      }
      forward = false;
    }
  } else {  // front
    if (prev == BACK) {
      for (int i = 0; i < buflen; i++) {
        analogreadbuffer[i]=mid;
      }
      if(Serial){Serial.print("before was back,start timer  ||");}
      outVolt = 0;
      forward=true;
      brake = true;
      if(timerrunning==false){
        timerstart = millis();
        timerrunning = true;
      }
    } else {
      brake = 0;
      outVolt = constrain((voltage - mid) * 6, 0.0, 3.3);
      forward = true;
    }
  }



  if (voltage < (mid-0.8) || voltage > (mid+0.8)) {
    outVolt = 0;  // Safety cutoff
    Serial.print("limits, outvolt=0, ||");
  }
  if (voltage==mid){
    outVolt=0;
    brake=0;
  }

  outVolt=outVolt/3; 

  int dacValue = constrain(outVolt * 1023.0, 0, 1023);
  analogWrite(A0, dacValue);

  digitalWrite(1, forward ? HIGH : LOW);      // Reverse line
  digitalWrite(2, brake ? LOW : HIGH);        // Brake line (active low)
  //digitalWrite(2,LOW); //braking
  if (Serial) {
    if (brake) {
      Serial.println("braking");
    } else if (forward) {
      Serial.print("forward, outvolt=");
      Serial.println(outVolt);
    } else {
      Serial.print("backward, outvolt=");
      Serial.println(outVolt);
    }
  }
  indexbuf++;
  delay(10);
}
