// ESP32 WiFi RC Car Controller — stable version
// IN1, IN2 = right motors | IN3, IN4 = left motors
// Connect to WiFi "ESP32_Car" then open 192.168.4.1

#include <WiFi.h>
#include <WebServer.h>

// ── WiFi Hotspot Credentials ──
const char* ssid     = "ESP32_Car";
const char* password = "12345678";

// ── L298N Pin Definitions ──
#define IN1  26   // Right motor forward
#define IN2  27   // Right motor backward
#define IN3  32   // Left motor forward
#define IN4  33   // Left motor backward

WebServer server(80);

volatile char currentCmd = 'S';

// ── Web Controller UI ──
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Car</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      background: #111;
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      height: 100vh;
      font-family: sans-serif;
      user-select: none;
      -webkit-user-select: none;
    }
    h2 { color: #fff; margin-bottom: 32px; letter-spacing: 2px; }
    .grid {
      display: grid;
      grid-template-columns: repeat(3, 90px);
      grid-template-rows: repeat(3, 90px);
      gap: 12px;
    }
    .btn {
      background: #222;
      border: 2px solid #444;
      border-radius: 16px;
      color: #fff;
      font-size: 28px;
      cursor: pointer;
      display: flex;
      align-items: center;
      justify-content: center;
      transition: background 0.1s, transform 0.1s;
      -webkit-tap-highlight-color: transparent;
      touch-action: none;
    }
    .btn.active { background: #0af; border-color: #0af; transform: scale(0.95); }
    .stop { background: #330000; border-color: #aa0000; }
    .stop.active { background: #ff2200; border-color: #ff2200; }
    #status { margin-top: 28px; color: #555; font-size: 14px; letter-spacing: 1px; }
    #ping   { margin-top: 8px; color: #333; font-size: 12px; }
  </style>
</head>
<body>
  <h2>ESP32 CAR</h2>
  <div class="grid">
    <div></div>
    <button class="btn" id="F" data-cmd="F">&#9650;</button>
    <div></div>
    <button class="btn" id="L" data-cmd="L">&#9664;</button>
    <button class="btn stop" id="S" data-cmd="S">&#9646;&#9646;</button>
    <button class="btn" id="R" data-cmd="R">&#9654;</button>
    <div></div>
    <button class="btn" id="B" data-cmd="B">&#9660;</button>
    <div></div>
  </div>
  <p id="status">idle</p>
  <p id="ping"></p>

  <script>
    const statusEl = document.getElementById('status');
    const pingEl   = document.getElementById('ping');
    const labels   = {F:'forward', B:'backward', L:'left', R:'right', S:'stopped'};

    let sending    = false;
    let pendingCmd = null;

    function send(cmd) {
      pendingCmd = cmd;
      if (sending) return;
      fire();
    }

    function fire() {
      if (pendingCmd === null) return;
      sending = true;
      const cmd = pendingCmd;
      pendingCmd = null;
      const t0 = Date.now();
      fetch('/cmd?val=' + cmd, { signal: AbortSignal.timeout(800) })
        .then(() => {
          statusEl.textContent = labels[cmd] || cmd;
          pingEl.textContent   = (Date.now() - t0) + 'ms';
          sending = false;
          fire();
        })
        .catch(() => {
          statusEl.textContent = 'reconnecting...';
          sending = false;
          setTimeout(() => fire(), 300);
        });
    }

    document.querySelectorAll('.btn').forEach(btn => {
      const cmd    = btn.dataset.cmd;
      const isStop = cmd === 'S';
      btn.addEventListener('pointerdown', e => { e.preventDefault(); btn.classList.add('active'); send(cmd); });
      if (!isStop) {
        btn.addEventListener('pointerup',    e => { e.preventDefault(); btn.classList.remove('active'); send('S'); });
        btn.addEventListener('pointerleave', e => { e.preventDefault(); btn.classList.remove('active'); send('S'); });
      } else {
        btn.addEventListener('pointerup', e => { e.preventDefault(); btn.classList.remove('active'); });
      }
    });

    const keyMap = {ArrowUp:'F', ArrowDown:'B', ArrowLeft:'L', ArrowRight:'R', ' ':'S'};
    document.addEventListener('keydown', e => { if (keyMap[e.key]) { e.preventDefault(); send(keyMap[e.key]); }});
    document.addEventListener('keyup',   e => { if (keyMap[e.key] && e.key !== ' ') send('S'); });

    setInterval(() => { if (!sending) send('S'); }, 2000);
  </script>
</body>
</html>
)rawliteral";

// ── Route Handlers ──
void handleRoot() {
  server.send(200, "text/html", index_html);
}

void handleCommand() {
  if (server.hasArg("val")) {
    currentCmd = server.arg("val")[0];
    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Missing command");
  }
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

// ── Motor Functions ──
// IN1/IN2 = right side | IN3/IN4 = left side

void moveForward() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);   // right forward
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);   // left forward
}

void moveBackward() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);   // right backward 
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);   // left backward 
}

void turnLeft() {
  // right forward, left backward = spin left
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  //digitalWrite(IN3, HIGH);  digitalWrite(IN4, LOW); 
}

void turnRight() {
  // right backward, left forward = spin right
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH); 
}

void stopMotors() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}

void applyCommand(char cmd) {
  switch (cmd) {
    case 'F': moveForward();  break;
    case 'B': moveBackward(); break;
    case 'L': turnLeft();     break;
    case 'R': turnRight();    break;
    case 'S': stopMotors();   break;
  }
}

// ── Setup ──
void setup() {
  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  stopMotors();

  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.softAP(ssid, password, 1, 0, 4);

  IPAddress IP = WiFi.softAPIP();
  Serial.print("AP IP: "); Serial.println(IP);

  server.on("/",     handleRoot);
  server.on("/cmd",  handleCommand);
  server.onNotFound( handleNotFound);
  server.begin();
  Serial.println("Server started.");
}

// ── Loop ──
void loop() {
  server.handleClient();
  applyCommand(currentCmd);
  delay(10);
}
