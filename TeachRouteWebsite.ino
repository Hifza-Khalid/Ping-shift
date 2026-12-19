#include <WiFiS3.h>
#include <EEPROM.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TimedRoads.h"
#include "WebPage.h"

// Set your own Wi-Fi password (8–63 characters) before using the car.
const char AP_NAME[]="TeachRoute";
const char AP_PASSWORD[]="TeachRoute-Local";
const bool USE_REAR_SONAR=false;
const uint8_t DRIVE_PWM=102;  // Measure the rates below at this PWM.
// Both sides on this chassis run backward with the driver's default polarity.
const bool INVERT_LEFT=true;
const bool INVERT_RIGHT=true;
const float CM_PER_SECOND=18.0f;
const float DEGREES_PER_SECOND=30.0f;
constexpr unsigned AUTO_DRIVE_RATE=5, AUTO_TURN_RATE=30;
const int STOP_CM=25;
const unsigned long MANUAL_TIMEOUT_MS=400, BROWSER_TIMEOUT_MS=1200;
const unsigned long CAL_TEST_MS=1000;
const int CAL_ADDRESS=32;
const uint16_t CAL_MAGIC=0x7453, LEGACY_CAL_MAGIC=0x7452;
struct LegacyCalibration { uint16_t magic, straight, turn, stop; };
struct Calibration {
  uint16_t magic, forward, reverse, left, right, frontStop, rearStop, turnStop,
           leftPwm, rightPwm, polarity;
};
Calibration calibration={CAL_MAGIC,(uint16_t)CM_PER_SECOND,(uint16_t)CM_PER_SECOND,
                         (uint16_t)DEGREES_PER_SECOND,(uint16_t)DEGREES_PER_SECOND,STOP_CM,STOP_CM,12,DRIVE_PWM,DRIVE_PWM,
                         (INVERT_LEFT?1:0)|(INVERT_RIGHT?2:0)};
bool calibrated=false;

const byte EN_LEFT=5, EN_RIGHT=6, IN1=7, IN2=8, IN3=9, IN4=10;
const byte TRIG_FRONT=2, ECHO_FRONT=3, TRIG_REAR=4, ECHO_REAR=11;
TimedRoads car(CM_PER_SECOND,DEGREES_PER_SECOND,USE_REAR_SONAR,STOP_CM);
WiFiServer server(80);
WiFiClient incoming;
bool armed=false, frontReady=false, rearNext=false;
bool websiteReady=false;
char manualDirection='0';
unsigned manualPower=100;
char testMotion='0';
unsigned long testStarted=0;
float appliedAutoFraction=0.f;
int frontCm=-1,rearCm=-2,appliedLeft=256,appliedRight=256;
unsigned long lastControl=0,lastSonar=0,lastManual=0,lastBrowser=0,clientStart=0;
unsigned long lastAccept=0;
unsigned long frontSample=0;
unsigned long handledFrontSample=0;
long waitFront=-1;
char line[240],requestPath[56];
size_t lineLength=0,requestBytes=0;
bool isPost=false,requestValid=false,hasControlHeader=false,firstLine=true,lineOverflow=false;

void motor(byte enable,byte a,byte b,int speed) {
  analogWrite(enable,0);
  digitalWrite(a,speed>0);
  digitalWrite(b,speed<0);
  analogWrite(enable,abs(speed));
}

void output(int left,int right) {
  if (left!=appliedLeft) {
    motor(EN_LEFT,IN1,IN2,calibration.polarity&1 ? -left : left);
    appliedLeft=left;
  }
  if (right!=appliedRight) {
    motor(EN_RIGHT,IN3,IN4,calibration.polarity&2 ? -right : right);
    appliedRight=right;
  }
}

void stopDrive(const char* reason) {
  manualDirection=testMotion='0';
  appliedAutoFraction=0.f;
  car.halt(reason);
  output(0,0);
}

bool validCalibration(const Calibration& data) {
  return data.magic==CAL_MAGIC &&
         data.forward<=100 && data.reverse<=100 && data.left<=250 && data.right<=250 &&
         data.frontStop<=80 && data.rearStop<=80 && data.turnStop<=50 &&
         data.leftPwm<=255 && data.rightPwm<=255 &&
         data.polarity<=3;
}

void applyCalibration(const Calibration& data) {
  calibration=data;
  car.calibrate(data.forward,data.reverse,data.left,data.right,data.frontStop,data.rearStop,data.turnStop);
  calibrated=true;
}

void loadCalibration() {
  Calibration data;
  EEPROM.get(CAL_ADDRESS,data);
  if (validCalibration(data)) { applyCalibration(data); return; }
  LegacyCalibration old;
  EEPROM.get(0,old);
  if (old.magic!=LEGACY_CAL_MAGIC) return;
  data=calibration;
  data.forward=data.reverse=old.straight;
  data.left=data.right=old.turn;
  data.frontStop=data.rearStop=old.stop;
  if (validCalibration(data)) applyCalibration(data);
}

int measureCm(byte trigger,byte echo) {
  digitalWrite(trigger,LOW); delayMicroseconds(2);
  digitalWrite(trigger,HIGH); delayMicroseconds(10); digitalWrite(trigger,LOW);
  const unsigned long pulse=pulseIn(echo,HIGH,23000);
  return pulse ? (int)(pulse/58) : -1;
}

void sonar() {
  if (millis()-lastSonar<70) return;
  if (USE_REAR_SONAR && rearNext) rearCm=measureCm(TRIG_REAR,ECHO_REAR);
  else {frontCm=measureCm(TRIG_FRONT,ECHO_FRONT); frontReady=true; ++frontSample;}
  rearNext=!rearNext;
  lastSonar=millis();
}

TimedRoads::Motion directionMotion(char direction) {
  if (direction=='f') return {1,0};
  if (direction=='b') return {-1,0};
  if (direction=='l') return {0,-1};
  if (direction=='r') return {0,1};
  return {0,0};
}

bool motionBlocked(TimedRoads::Motion move) {
  return (move.forward>0 && TimedRoads::near(frontCm,calibration.frontStop)) ||
         (move.forward<0 && TimedRoads::near(rearCm,calibration.rearStop)) ||
         (move.turn && (TimedRoads::near(frontCm,calibration.turnStop) ||
                        TimedRoads::near(rearCm,calibration.turnStop)));
}

void applyMotion(TimedRoads::Motion move,unsigned power) {
  const int left=calibration.leftPwm*power/100;
  const int right=calibration.rightPwm*power/100;
  output(left*(move.forward+move.turn),right*(move.forward-move.turn));
}

int limitedPwm(unsigned baseline,unsigned measured,unsigned limit) {
  if (!measured) return 0;
  return measured<=limit ? baseline : baseline*limit/measured;
}

float autoFraction(unsigned measured,unsigned limit,int left,int right) {
  const float leftFraction=(float)left/calibration.leftPwm;
  const float rightFraction=(float)right/calibration.rightPwm;
  const float fastest=leftFraction>rightFraction?leftFraction:rightFraction;
  const float fractionLimit=(float)limit/measured;
  return fastest<fractionLimit?fastest:fractionLimit;
}

void applyAutoMotion(TimedRoads::Motion move) {
  if (!move.forward && !move.turn) { appliedAutoFraction=0; output(0,0); return; }
  const unsigned measured=move.forward>0?calibration.forward:move.forward<0?calibration.reverse:
                          move.turn<0?calibration.left:calibration.right;
  const unsigned limit=move.forward?AUTO_DRIVE_RATE:AUTO_TURN_RATE;
  const int left=limitedPwm(calibration.leftPwm,measured,limit);
  const int right=limitedPwm(calibration.rightPwm,measured,limit);
  if (!left || !right) {stopDrive("Check motor power and calibration for this movement");return;}
  appliedAutoFraction=autoFraction(measured,limit,left,right);
  output(left*(move.forward+move.turn),right*(move.forward-move.turn));
}

void runDrive() {
  const unsigned long timestamp=millis(),elapsed=timestamp-lastControl;
  lastControl=timestamp;
  const bool freshFront=frontSample!=handledFrontSample;
  handledFrontSample=frontSample;
  if (!armed) return;
  if (timestamp-lastBrowser>BROWSER_TIMEOUT_MS) {
    armed=false; stopDrive("Browser link lost. Enable drive again"); return;
  }
  TimedRoads::Motion move={0,0};
  bool routeActive=false;
  if (testMotion!='0') {
    if (timestamp-testStarted>=CAL_TEST_MS) {
      armed=false; stopDrive("Test complete. Enter the measured distance or angle"); return;
    }
    move=directionMotion(testMotion);
  } else if (car.phase!=TimedRoads::Idle) {
    routeActive=true;
    if (elapsed>180 && (appliedLeft||appliedRight)) {stopDrive("Control delay. Recheck the car's position"); return;}
    if (car.phase==TimedRoads::Travel && waitFront==(long)frontSample) {appliedAutoFraction=0; output(0,0); return;}
    const TimedRoads::Phase phase=car.phase;
    const int lane=car.nextRoad();
    car.update(elapsed*appliedAutoFraction/1000.f,frontCm,rearCm,freshFront);
    if (phase==car.phase && lane==car.nextRoad()) move=car.motion();
    else if (car.phase==TimedRoads::Travel) waitFront=(long)frontSample;
  } else if (timestamp-lastManual<=MANUAL_TIMEOUT_MS) {
    move=directionMotion(manualDirection);
  } else if (manualDirection!='0') {
    armed=false; stopDrive("Manual signal lost. Enable drive again"); return;
  }
  if (motionBlocked(move)) {
    if (testMotion!='0') {armed=false; stopDrive("Calibration test stopped by sonar"); return;}
    if (manualDirection!='0') stopDrive("Obstacle close. Release and drive clear");
    appliedAutoFraction=0;
    output(0,0);
  } else if (routeActive) applyAutoMotion(move);
  else { appliedAutoFraction=0; applyMotion(move,testMotion!='0'?100:manualPower); }
}

void respond(const char* status,const char* type,const char* content) {
  char reply[540];
  const size_t length=strlen(content);
  const int header=snprintf(reply,sizeof(reply),"HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                            status,type,(unsigned long)length);
  if (header<0 || header>=(int)sizeof(reply)) return;
  if (length<sizeof(reply)-(size_t)header) {
    memcpy(reply+header,content,length+1);
    incoming.print(reply);
    return;
  }
  incoming.print(reply);
  incoming.print(content);
}

void respondState() {
  char json[440];
  snprintf(json,sizeof(json),"{\"armed\":%s,\"point\":%d,\"road\":%d,\"blocked\":%u,\"front\":%d,\"rear\":%d,\"forward\":%u,\"reverse\":%u,\"left\":%u,\"right\":%u,\"frontStop\":%u,\"rearStop\":%u,\"turnStop\":%u,\"leftPwm\":%u,\"rightPwm\":%u,\"polarity\":%u,\"calibrated\":%s,\"testing\":%s,\"message\":\"%s\"}",
           armed?"true":"false",car.phase==TimedRoads::Idle?car.point:-1,car.nextRoad(),car.blocked,frontCm,rearCm,
           (unsigned)calibration.forward,(unsigned)calibration.reverse,(unsigned)calibration.left,(unsigned)calibration.right,
           (unsigned)calibration.frontStop,(unsigned)calibration.rearStop,(unsigned)calibration.turnStop,
           (unsigned)calibration.leftPwm,(unsigned)calibration.rightPwm,(unsigned)calibration.polarity,
           calibrated?"true":"false",testMotion!='0'?"true":"false",car.message);
  respond("200 OK","application/json",json);
}

bool command(const char* path) {
  const unsigned long timestamp=millis();
  if (!strcmp(path,"/stop")) {
    armed=false; stopDrive("Stopped"); return true;
  }
  if (!strncmp(path,"/cal/",5) && !armed) {
    uint16_t v[10]; char extra;
    if (sscanf(path+5,"%3hu/%3hu/%3hu/%3hu/%3hu/%3hu/%3hu/%3hu/%3hu/%1hu%c",
               &v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&v[6],&v[7],&v[8],&v[9],&extra)!=10) return false;
    Calibration data={CAL_MAGIC,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9]};
    if (!validCalibration(data)) return false;
    EEPROM.put(CAL_ADDRESS,data);
    Calibration check;
    EEPROM.get(CAL_ADDRESS,check);
    if (memcmp(&data,&check,sizeof(data))) return false;
    applyCalibration(check);
    car.message="Calibration saved";
    return true;
  }
  if (!strncmp(path,"/test/",6) && strlen(path)==7 && strchr("fblr",path[6]) && armed && frontReady &&
      car.phase==TimedRoads::Idle && manualDirection=='0' && testMotion=='0') {
    const char direction=path[6];
    const TimedRoads::Motion move=directionMotion(direction);
    if (motionBlocked(move)) return false;
    car.manual();
    car.message="One-second calibration test running";
    testMotion=direction;
    testStarted=lastBrowser=timestamp;
    applyMotion(move,100);
    return true;
  }
  if (testMotion!='0') return false;
  if (!strcmp(path,"/arm") && frontReady) {
    armed=true; lastBrowser=timestamp; car.message="Drive enabled"; return true;
  }
  if (!strcmp(path,"/clear") && car.phase==TimedRoads::Idle && manualDirection=='0') {
    car.blocked=0; car.message="Roads reopened"; return true;
  }
  if (!strncmp(path,"/start/",7) && strlen(path)==10 && path[8]=='/' && manualDirection=='0') {
    return car.setStart(path[7]-'0',path[9]-'0');
  }
  if (!strncmp(path,"/go/",4) && strlen(path)==5 && armed && manualDirection=='0') {
    if (!calibration.forward || !calibration.leftPwm || !calibration.rightPwm) {
      car.message="Set a forward speed and power for both motors before using automatic drive";
      return true;
    }
    lastBrowser=lastControl=timestamp;
    waitFront=(long)frontSample;
    return car.go(path[4]-'0');
  }
  if (!strncmp(path,"/drive/",7) && strlen(path)>=8) {
    const char dir=path[7];
    unsigned power=100;
    if (path[8]) {
      char extra;
      if (sscanf(path+8,"/%3u%c",&power,&extra)!=1 || power>100) return false;
    }
    if (dir=='0') {
      manualDirection='0';
      if (car.phase==TimedRoads::Idle) {appliedAutoFraction=0; output(0,0);}
      return true;
    }
    if (!armed || !strchr("fblr",dir)) return false;
    if (manualDirection!=dir) car.manual();
    manualPower=power;
    if (!power) output(0,0);
    manualDirection=dir; lastManual=lastBrowser=timestamp;
    return true;
  }
  return false;
}

void finishRequest() {
  if (!requestValid) respond("400 Bad Request","text/plain","Invalid request");
  else if (isPost) {
    if (!hasControlHeader) respond("403 Forbidden","text/plain","Open the local control page");
    else if (command(requestPath)) respondState();
    else respond("409 Conflict","text/plain","Command unavailable. Check drive enable and start position.");
  } else if (!strcmp(requestPath,"/")) respond("200 OK","text/html; charset=utf-8",WEBSITE);
  else if (!strcmp(requestPath,"/status")) {
    lastBrowser=millis();
    respondState();
  } else respond("404 Not Found","text/plain","Page not found");
  incoming.stop();
}

void serviceWebsite() {
  if (!incoming) {
    if (millis()-lastAccept<8) return;
    lastAccept=millis();
    incoming=server.accept();
    if (!incoming) return;
    clientStart=millis(); lineLength=requestBytes=0;
    firstLine=true; lineOverflow=requestValid=hasControlHeader=false;
  }
  if (millis()-clientStart>450 || requestBytes>=4096) {incoming.stop(); return;}
  uint8_t chunk[192];
  const int available=incoming.available();
  if (available<=0) return;
  const int count=incoming.read(chunk,available<(int)sizeof(chunk)?available:sizeof(chunk));
  for (int offset=0;offset<count;++offset) {
    ++requestBytes;
    const char c=(char)chunk[offset];
    if (c=='\r') continue;
    if (c!='\n') {
      if (lineLength+1<sizeof(line)) line[lineLength++]=c;
      else lineOverflow=true;
      continue;
    }
    line[lineLength]=0;
    if (firstLine) {
      char method[8],version[10];
      requestValid=!lineOverflow && sscanf(line,"%7s %55s %9s",method,requestPath,version)==3 &&
                   (!strcmp(method,"GET") || !strcmp(method,"POST")) && !strncmp(version,"HTTP/1.",7);
      isPost=requestValid && !strcmp(method,"POST");
      firstLine=false;
    } else if (!lineLength) {finishRequest(); return;}
    else if (!lineOverflow) {
      for (size_t i=0;i<lineLength;++i) line[i]=(char)tolower((unsigned char)line[i]);
      if (!strcmp(line,"x-teachroute: 1")) hasControlHeader=true;
    }
    lineLength=0; lineOverflow=false;
  }
}

void setup() {
  const byte outputs[]={EN_LEFT,EN_RIGHT,IN1,IN2,IN3,IN4,TRIG_FRONT};
  for (byte pin : outputs) pinMode(pin,OUTPUT);
  pinMode(ECHO_FRONT,INPUT);
  if (USE_REAR_SONAR) {pinMode(TRIG_REAR,OUTPUT); pinMode(ECHO_REAR,INPUT);}
  output(0,0);
  loadCalibration();
  Serial.begin(115200);
  if (WiFi.beginAP(AP_NAME,AP_PASSWORD)!=WL_AP_LISTENING) {
    Serial.println("Could not start Wi-Fi. Check board and Wi-Fi firmware.");
    return;
  }
  server.begin();
  websiteReady=true;
  Serial.print("TeachRoute website: http://");
  Serial.println(WiFi.localIP());
}

void loop() {
  if (!websiteReady) return;
  sonar();
  runDrive();
  serviceWebsite();
}
