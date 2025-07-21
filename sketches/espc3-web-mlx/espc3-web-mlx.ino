#include <Wire.h>
#include <Adafruit_MLX90640.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>

Adafruit_MLX90640 mlx;
float frame[32 * 24];

#define RXD2 4  //useless unused, at least for now
#define TXD2 7
#define BUZZER_PIN 2
#define LASER_PIN 3 

const char *ssid = "LaserTurret";
const char *password = "1234567890";  
// HTML page with buttons
const char *html PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
  <head>
    <meta charset="UTF-8">
    <title>6x6 Button Matrix</title>
    <style>
      .grid {
        display: inline-grid;
        grid-template-columns: repeat(7, 70px);
        grid-template-rows: repeat(7, 70px);
        gap: 5px;
        padding: 20px;
      }
      .bar{
        display: inline;
      }
      .grid button {
        font-size: 14px;
        padding: 10px;
      }
	  #thermalCanvas{
		  width: 320px;      /* 10x scale */
		  height: 240px;
		  image-rendering: pixelated;  /* Prevents blurring, needed? */

	  }
    </style>
  </head>
  <body>
  <div class="grid" id="buttonGrid"></div>
  <div class="bar">
      <button onclick="fetch(`/home/y`)">vertical home</button>
      <button onclick="fetch(`/home/x`)">horizontal home</button>
  </div>

  <script>
    const grid = document.getElementById('buttonGrid');
    for (let y = 0; y < 7; y++) {
      for (let x = 0; x < 7; x++) {
        const button = document.createElement('button');
        button.textContent = `(${x-3}, ${3-y})`;
        button.onclick = () => {
          console.log(`Clicked: x=${x}, y=${y}`);
          fetch(`/btn?x=${x}&y=${y}`);
        };
        grid.appendChild(button);
      }
    }
  </script>
  <canvas id="thermalCanvas" width="32" height="24"></canvas>
  <script>

	const canvas = document.getElementById('thermalCanvas');
	const ctx = canvas.getContext('2d');

	let fncs = async ()=>{
		let startt = Date.now();
		let rsp	= await(await fetch("/image")).text();
		vals = rsp.split("\t");
		let max = 0;
		let min = 250;
		for(let i = 0; i< vals.length; i++){
			vals[i] = Number.parseFloat(vals[i])
			if(vals[i] > max){
				max = vals[i];
			}
			if(vals[i] < min){
				min = vals[i];
			}
		}
		console.log(`Max: ${max}, Min: ${min}`);
		for(let i = 0; i< vals.length; i++){
			let normT = (vals[i]-min)/(max-min) ;
			drawThermalPixel(i, normT);
		}
		let delay = 200 - (Date.now() - startt);
		setTimeout(fncs,delay);
	}
	fncs();

	function drawThermalPixel(i, temp) {

		const imageData = ctx.getImageData(0, 0, canvas.width, canvas.height);
		const data = imageData.data;
		const index = i * 4;

		let cl = thermalColor(temp);

		data[index] = cl[0];     // R
		data[index + 1] = cl[1];   // G
		data[index + 2] = cl[2];   // B
		data[index + 3] = 255; // A

		ctx.putImageData(imageData, 0, 0);
	}

	function thermalColor(value) {
	  // Clamp value between 0 and 1
	  value = Math.max(0, Math.min(1, value));

	  let r = 0, g = 0, b = 0;

    // 0-.33   : gradually from #000000 to #0000ff
    //  increase blue component gradually
    // .33-.66 : gradually from #0000ff to #ff0000
    //  decrease blue while increasing red
    // .66-1   : gradually from #0000ff to #ffffff
    // increase blue and green 

	  if (value < 0.33) {
		// Black to Blue
		const t = value / 0.33;
		r = 0;
		g = 0;
		b = Math.round(255 * t);
	  } else if (value < 0.66) {
		// Blue to Red
		const t = (value - 0.33) / 0.33;
		r = Math.round(255 * t);
		g = 0;
		b = Math.round(255 * (1 - t));
	  } else {
		// Red to White
		const t = (value - 0.66) / 0.34;
		r = 255;
		g = Math.round(255 * t);
		b = Math.round(255 * t);
	  }

	  return [r, g, b];
	}

  </script>
  </body>
</html>
)rawliteral";

AsyncWebServer server(80); //exactly like the normal <WebServer.h> but doesn't need server.handleClient();


char applyChecksum(char msg) {
  //Checksum: first 2 bits (most valuable) set to have even bits and odd bits parity
  bool evenParity = 0;
  bool oddParity = 0;
  for (int b = 0; b < 6; b++) {  //skip the 2 most significant bits, they will be overridden by checksum
    char bit = (msg >> b) & 1;   //get bit at place b
    if (b % 2 == 0) {
      evenParity ^= bit;  // invert if bit = 1 (even bits)
    } else {
      oddParity ^= bit;  // same but odd
    }
  }
  msg |= 64 * evenParity;  //bit 2^6 set as evenParity
  msg |= 128 * oddParity;  //bit 2^7 set as oddParity
  return msg;
}

void sendCmdAim(char msg) {
  Serial1.print(applyChecksum(msg));
}

#define STEPS 15
void playRandomBlaster() {
  int startFreq = random(800, 1500);
  int endFreq = random(100, 500);
  int step = (startFreq - endFreq) / STEPS;

  for (int freq = startFreq; freq >= endFreq; freq -= step) {
    ledcWriteTone(BUZZER_PIN, freq);
    vTaskDelay(12 / portTICK_PERIOD_MS);//8ms for 25 steps
  }
  ledcWriteTone(BUZZER_PIN, 0);
}

void fire() {
  playRandomBlaster();
}

TaskHandle_t FireSFXHandle = NULL;
void fireTask(void *param) {
  fire();
  
  digitalWrite(LASER_PIN, LOW);  // turn the laser off/on
  TaskHandle_t *handle = (TaskHandle_t *)param;
  *handle = NULL; //set handle to NULL 
  vTaskDelete(NULL);
}


void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(LASER_PIN, OUTPUT);
  ledcAttach(BUZZER_PIN, 2000, 8); // Set up the PWM pin 
  digitalWrite(LED_BUILTIN, HIGH);  // turn the LED off?

  ///////////SERIAL+WIFI INIT ////////////
  Serial.begin(115200);

  bool o = false;//variabile per il blinking del led 
  unsigned long start = millis();
  while (!Serial && millis() - start < 500) {  // wait max 0.5 sec, else no serial for you (no serial if powered on 5v pin)
    delay(50);
    o = !o;
    digitalWrite(LED_BUILTIN, o ? HIGH : LOW);  // turn the LED off/on
  }                                             //Wait for user to open terminal
  Serial.println("Begin!");


  Serial1.begin(9600, SERIAL_8N1, RXD2, TXD2);  //This is needed but cannot respond (only tx is really connected)
  //no delay needed since wifi needs time

  
  /*  //Modalità client WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    o = !o;
    digitalWrite(LED_BUILTIN, o ? HIGH : LOW);  // turn the LED off/on
    Serial.println("\nWiFi connected. IP: " + WiFi.localIP().toString());
  }
  /*/ //Modalità AP
  WiFi.softAP(ssid, password);
  Serial.println("Created new Wifi with SSID:'" + String(ssid) + "' with password:' "+String(password)+"'");
  IPAddress ip = WiFi.softAPIP();
  Serial.print("Server IP address: ");
  Serial.println(ip);
  //*/



  ////////////WEB SERVER INIT /////////////////
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", html);
  });


  server.on("/image", HTTP_GET, [](AsyncWebServerRequest *request) {
    String dbufs = "";
    for (int i = 0; i < 24; i++) {
      for (int j = 0; j < 32; j++) {
        dbufs += String(frame[i * 32 + j]) + '\t';
      }
      //dbufs += '';
    }
    request->send(200, "text/plain", dbufs);
  });

  server.on("/btn", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("x") && request->hasParam("y")) {
      int x = request->getParam("x")->value().toInt();//ottieni parametri GET
      int y = request->getParam("y")->value().toInt();
      if (x > 6) x = 6;
      if (x < 0) x = 0;
      if (x == 3) {
        x = 0;
      } else if (x < 3) {
        x++;
      }
      if (y > 6) y = 6;
      if (y < 0) y = 0;
      if (y == 3) {
        y = 0;
      } else if (y < 3) {
        y++;
      }
      /** create binary format :
          0   0   y   y   y   x   x   x
        x = 3 --> 000
        x < 3 --> -1
      */
      char pkt = 00000000;
      pkt += x;
      pkt += (y << 3);

      sendCmdAim(pkt);

      request->send(200, "text/plain", "OK");
    } else {
      request->send(200, "text/plain", "send xy delatas");
    }
  });

  server.on("/home/x", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(7);  //xx000111
    request->send(200, "text/plain", "OK");
  });
  server.on("/home/y", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(56);  //xx111000
    request->send(200, "text/plain", "OK");
  });
  server.on("/home", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(63);  //xx111111
    request->send(200, "text/plain", "OK");
  });

  server.begin();  //Start server
  Serial.println("HTTP server started");
  digitalWrite(LED_BUILTIN, LOW);  //led on?

  //////////MLX90640 INIT /////////////////
  // Pins: SDA=6, SCL=9
  Wire.begin(6, 9);       
  Wire.setClock(400000);  // Fast Mode

  if (!mlx.begin(0x33, &Wire)) {
    Serial.println("MLX90640 not found! (Stopped)");
    while (1)
      ;
  }
 //configurazione parametri camera
  mlx.setMode(MLX90640_CHESS);
  mlx.setResolution(MLX90640_ADC_17BIT);
  mlx.setRefreshRate(MLX90640_8_HZ);

  Serial.println("MLX90640 ready ✅");

  digitalWrite(LED_BUILTIN, LOW);  //led on?
}


void loop() {
  
  if (mlx.getFrame(frame) != 0) {
    Serial.println("Failed to get frame 😓");
    return;
  }

  Serial.println("Frame");

  digitalWrite(LASER_PIN, HIGH);  // turn the laser off/on
  //fire();
  //audio LAGS WHEN WEB STREAMING
  if (FireSFXHandle == NULL) {  //avoid multiple tasks at the same time
    xTaskCreate(
      fireTask,        // funzione
      "PlaySFX",  // nome
      2048,            // stack size
      &FireSFXHandle,  // passo l'handle così viene settato a null prima di cancellare la task
      20,               // priorità (0 = idle, 1 = bassa, 2+ = alta)
      &FireSFXHandle   // handle opzionale
    );
  }


}