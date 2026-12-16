/*
  StormCar — "hands" firmware for the ESP32-WROVER  (v2: + buzzer)
  ---------------------------------------------------------------
  The ESP32 is the hands. It makes its own Wi-Fi, serves a tiny
  page, moves the steering servo, and beeps the buzzer when the
  phone (the brain) tells it to.

  PINS
    GPIO 12  steering servo signal   (servo +5V/GND from the car's box BEC)
    GPIO 13  buzzer (+ to 13, - to GND)   <-- your buzzer
    GPIO 14  throttle ESC signal     (later, when you add an ESC)

  WHAT THE PHONE CALLS
    /s?a=-100..100     steer (−left .. +right)
    /beep?t=arrive     happy jingle  (GPS destination reached)
    /beep?t=stop       "ease off the throttle" sound
    /beep?t=go         "you can go / give throttle" blip

  Throttle is still yours on the remote for now.
  Board: ESP32-WROVER (Arduino-ESP32 core 3.x)
*/

#include <WiFi.h>
#include <WebServer.h>

const char* AP_SSID = "StormCar";
const char* AP_PASS = "stormcar1";

const int SERVO_PIN = 12;
const int BUZZ_PIN  = 13;
// const int THROTTLE_PIN = 14;   // uncomment when you add the ESC

const int STEER_MIN_US = 1000, STEER_MID_US = 1500, STEER_MAX_US = 2000;
const int SERVO_RES = 16;

WebServer server(80);
int currentAngle = 0;

// ---------- steering ----------
void writeServoUs(int us){
  if(us<STEER_MIN_US) us=STEER_MIN_US;
  if(us>STEER_MAX_US) us=STEER_MAX_US;
  uint32_t duty=(uint32_t)((us/20000.0)*((1<<SERVO_RES)-1));
  ledcWrite(SERVO_PIN, duty);
}
void setSteering(int a){
  if(a<-100)a=-100; if(a>100)a=100; currentAngle=a;
  int us = a>=0 ? STEER_MID_US + (long)(STEER_MAX_US-STEER_MID_US)*a/100
                : STEER_MID_US + (long)(STEER_MID_US-STEER_MIN_US)*a/100;
  writeServoUs(us);
}

// ---------- buzzer (non-blocking melody player) ----------
struct Note { int f; int d; };            // freq Hz (0 = rest), ms
Note mArrive[] = {{784,120},{988,120},{1319,220},{0,60},{1319,160}};   // happy rising
Note mStop[]   = {{330,180},{0,80},{330,180},{0,80},{262,260}};         // low "ease off"
Note mGo[]     = {{988,90},{1319,150}};                                 // quick "go"
Note* seq=nullptr; int seqLen=0, seqIdx=0; unsigned long noteStart=0;

void playMelody(Note* m,int n){ seq=m; seqLen=n; seqIdx=0; noteStart=millis();
  ledcWriteTone(BUZZ_PIN, m[0].f); }
void updateBuzzer(){
  if(!seq) return;
  if(millis()-noteStart >= (unsigned)seq[seqIdx].d){
    seqIdx++;
    if(seqIdx>=seqLen){ ledcWriteTone(BUZZ_PIN,0); seq=nullptr; return; }
    noteStart=millis();
    ledcWriteTone(BUZZ_PIN, seq[seqIdx].f);
  }
}

// ---------- page ----------
const char* PAGE = R"HTML(
<!doctype html><html><head><meta name=viewport content="width=device-width,initial-scale=1">
<style>body{font-family:system-ui;margin:0;background:#111;color:#eee;text-align:center;display:flex;
flex-direction:column;height:100vh;justify-content:center;gap:18px}input[type=range]{width:80%;height:40px}
#v{font-size:38px;font-weight:600}button{padding:12px 20px;font-size:15px;border-radius:12px;border:0;background:#2b7;color:#fff;margin:4px}</style></head><body>
<h3>StormCar — test</h3><div id=v>0</div>
<input id=s type=range min=-100 max=100 value=0 oninput="send(this.value)" onchange="z()">
<div><button onclick="z()">Centre</button></div>
<div><button onclick="fetch('/beep?t=arrive')">arrive</button>
<button onclick="fetch('/beep?t=stop')">stop</button>
<button onclick="fetch('/beep?t=go')">go</button></div>
<script>let t=0;function send(a){v.textContent=a;clearTimeout(t);t=setTimeout(()=>fetch('/s?a='+a),20)}
function z(){s.value=0;v.textContent=0;fetch('/s?a=0')}</script></body></html>
)HTML";

void handleRoot(){ server.send(200,"text/html",PAGE); }
void handleSteer(){ if(server.hasArg("a")) setSteering(server.arg("a").toInt());
  server.send(200,"text/plain",String(currentAngle)); }
void handleBeep(){
  String t=server.arg("t");
  if(t=="arrive") playMelody(mArrive,sizeof(mArrive)/sizeof(Note));
  else if(t=="stop") playMelody(mStop,sizeof(mStop)/sizeof(Note));
  else if(t=="go") playMelody(mGo,sizeof(mGo)/sizeof(Note));
  server.send(200,"text/plain","ok");
}

void setup(){
  Serial.begin(115200);
  ledcAttach(SERVO_PIN, 50, SERVO_RES);     // 50 Hz servo
  setSteering(0);
  ledcAttach(BUZZ_PIN, 2000, 10);           // buzzer channel (tone freq set later)
  ledcWriteTone(BUZZ_PIN, 0);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("AP at "); Serial.println(WiFi.softAPIP());  // 192.168.4.1

  server.on("/", handleRoot);
  server.on("/s", handleSteer);
  server.on("/beep", handleBeep);
  server.begin();
}

void loop(){
  server.handleClient();
  updateBuzzer();
}
