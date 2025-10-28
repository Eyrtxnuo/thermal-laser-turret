#include "webpage.h"
/**
  La pagina web è in un file a parte per evitare confusione nel codice.
 */
// HTML home page
const char *html PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">

<head>
	<meta charset="UTF-8" />
	<meta name="viewport" content="width=device-width, initial-scale=1" />
	<title>6x6 Button Matrix</title>
	<!-- Bootstrap CSS -->
	<link href="https://cdn.jsdelivr.net/npm/bootstrap@5.3.3/dist/css/bootstrap.min.css" rel="stylesheet"
		integrity="sha384-QWTKZyjpPEjISv5WaRU9OFeRpok6YctnYmDr5pNlyT2bRjXh0JMhjY6hW+ALEwIH" crossorigin="anonymous">
	<style>
		body {
			min-height: 100vh;
			padding-top: 56px;
			/* navbar height */
			background: #0d1117;
			/* dark theme */
			color: #f8f9fa;
			font-family: system-ui, Arial, sans-serif;
		}

		.main-wrapper {
			min-height: calc(100vh - 56px);
		}

		#thermalCanvas {
			/* Increased ~35% from 320x240 to 432x324 */
			width: 432px;
			height: 324px;
			image-rendering: pixelated;
			border: 2px solid #444;
			border-radius: 6px;
			background: #000;
			box-shadow: 0 0 12px rgba(0, 0, 0, .6);
			cursor: crosshair;
			/* Non so perchè non serve altro codice, ma trasform cambia anche l'output di offsetX
			(offsetX ritorna le coordinate come se non fosse invertito? le coordinate sono basate sull'oggetto, prima della trasformazione?) */
			transform: scaleX(-1);
		}

		.stream-wrapper {
			position: relative;
		}

		.overlay-status {
			top: 0;
			left: 50%;
			display: flex;
			gap: .8rem;
			user-select: none;
			-webkit-user-select: none;
			/* Safari fa il diverso e non supporta user-select 😡 */
			transition: opacity .2s ease-in-out;
			padding: .5rem;
			justify-content: center;
			flex-wrap: nowrap;
			align-items: center;
		}

		/* .overlay-status:hover {
			opacity: 0;
		} */

		.grid {
			display: grid;
			grid-template-columns: repeat(7, 1fr);
			grid-template-rows: repeat(7, 70px);
			gap: 6px;
			margin: 1rem 0 1.25rem;
			width: calc(70px * 7 + 6px * 6);
			max-width: calc(100vw - 2em);
		}

		.grid button {
			font-size: 13px;
			padding: .5rem .25rem;
			border-radius: 6px;
			border: 1px solid #30363d;
			background: linear-gradient(#1f242b, #161b22);
			color: #e6edf3;
			transition: .15s;
		}

		.grid button:hover {
			background: #0d1117;
			box-shadow: 0 0 12px rgba(0, 0, 0, .6);
			transform: translateY(-2px);
		}

		.action-bar button {
			min-width: 140px;
			border-color: #30363d;
		}

		.status-badge {
			font-variant-numeric: tabular-nums;
		}

		input.form-check-input[type=checkbox].switch-undefined {
			background-position: center;
			background-color: #676767;
			border-color: #989898;
			transition: 0.3s;
		}
	</style>
</head>

<body class="d-flex flex-column" data-bs-theme="dark">
	<!-- Sticky Status / Nav Bar -->
	<nav class="navbar bg-dark fixed-top shadow-sm py-2 px-3">
		<span class="navbar-brand mb-0 h6">Self aiming laser turret</span>
		<div class="d-flex gap-3 small">
			<span id="heapText" class="badge text-bg-secondary status-badge" data-bs-toggle="tooltip"
				data-bs-title="0 / 368000 B" data-bs-placement="bottom" data-bs-animation="false">
				Heap: <span class="heap-perc">--</span>

				<div class="progress" style="display:inline-flex; width:100px; height:7px;">
					<div id="heapProgressBar" class="progress-bar" role="progressbar" style="width:0; height:100%;">
					</div>

					<div id="maxContiguousBar" class="progress-bar" role="progressbar"
						style="opacity: 30%;width:0; height:100%;">
					</div>
				</div>

			</span>
			<span id="resetText" class="badge text-bg-info status-badge" data-bs-toggle="tooltip" data-bs-title=" "
				data-bs-placement="bottom" data-bs-animation="false">
				Last Reset: <span class="reset-status">--</span>
			</span>
			<span id="coreTempText" class="badge text-bg-primary status-badge">Core: --°C</span>
			<span id="wifiText" class="badge text-bg-success status-badge">WiFi: -- </span>
		</div>
	</nav>



	<main class="main-wrapper container d-flex flex-column justify-content-center align-items-center py-4">
		<!-- Canvas on top -->

		<div id="tempLabel" class="position-fixed bg-dark text-light p-1 rounded"
			style="opacity:0;pointer-events:none;transition:opacity 0.2s;font-size:0.9rem;z-index:10;">Temp: --°C</div>
		<div class="mb-4 text-center stream-wrapper">
			<div class="overlay-status" id="overlay-status">
				<span id="statusText" class="badge text-bg-secondary status-badge">Status: Init</span>
				<span id="fpsText" class="badge text-bg-info status-badge">FPS: --</span>
				<span id="rangeText" class="badge text-bg-warning text-dark status-badge">Range: --</span>
			</div>

			<canvas id="thermalCanvas" width="32" height="24" aria-label="Thermal image"></canvas>

			<div class="form-text text-secondary mt-2">Live thermal feed (32x24)</div>
		</div>
		<div class="form-check form-switch">
			<input class="form-check-input switch-undefined" disabled type="checkbox" role="switch" id="switchAim">
			<label class="form-check-label" for="switchAim">Image-based aiming</label>
		</div>
		<!-- Button Matrix -->
		<div id="buttonGrid" class="grid"></div>

		<!-- Bottone Home composto -->
		<div class="action-bar d-flex justify-content-center">
			<!-- Bottone Home completo -->
			<button class="btn btn-outline-light d-flex align-items-center justify-content-center" id="homeAllBtn"
				type="button"
				style="min-width:200px;border-bottom-right-radius:0;border-top-right-radius:0;">Home</button>
			<!-- Bottone home composito -->
			<div class="d-flex flex-column" style="min-width:100px;">
				<button class="btn btn-outline-light" id="homeXBtn" type="button"
					style="border-bottom-left-radius:0;border-top-left-radius:0;border-bottom-right-radius:0;">Horizontal</button>
				<button class="btn btn-outline-light" id="homeYBtn" type="button"
					style="border-bottom-left-radius:0;border-top-left-radius:0;border-top-right-radius:0;">Vertical</button>
			</div>
		</div>
	</main>

	<script src="utils.js"></script>

	<!-- Bootstrap JS -->
	<script src="https://cdn.jsdelivr.net/npm/bootstrap@5.3.3/dist/js/bootstrap.bundle.min.js"
		integrity="sha384-YvpcrYf0tY3lHB60NNkmXc5s9fDVZLESaAA55NDzOxhy9GkcIdslK1eN7N6jIeHz"
		crossorigin="anonymous"></script>

	<script>
		//Tooltip initialization
		const tooltipTriggerList = document.querySelectorAll('[data-bs-toggle="tooltip"]')
		const tooltipList = [...tooltipTriggerList].map(tooltipTriggerEl => new bootstrap.Tooltip(tooltipTriggerEl))


		//My code
		let ws;
		wsReconnect();


		let canvasPage = 1; // thermalheatmap = 1, pixel class map = 2

		let lastVals = Array(32 * 24).fill(0);

		// Costruzione della griglia di bottoni 7x7
		const grid = document.getElementById('buttonGrid');
		for (let y = 0; y < 7; y++) {
			for (let x = 0; x < 7; x++) {
				const button = document.createElement('button');
				button.type = 'button';
				button.className = 'btn btn-secondary';
				button.textContent = `(${x - 3}, ${3 - y})`;
				button.addEventListener('click', () => {
					fetch(`/btn?x=${x}&y=${y}`)
						.catch(err => console.error('Button fetch error', err));
				});
				grid.appendChild(button);
			}
		}

		// Home buttons (composti)
		const homeAllBtn = document.getElementById('homeAllBtn');
		homeAllBtn.onclick = () => fetch('/home').catch(console.error);
		const homeXBtn = document.getElementById('homeXBtn');
		homeXBtn.onclick = () => fetch('/home/x').catch(console.error);
		const homeYBtn = document.getElementById('homeYBtn');
		homeYBtn.onclick = () => fetch('/home/y').catch(console.error);

		// Logica thermal canvas
		const canvas = document.getElementById('thermalCanvas');
		const ctx = canvas.getContext('2d');
		const statusText = document.getElementById('statusText');
		const fpsText = document.getElementById('fpsText');
		const rangeText = document.getElementById('rangeText');
		const coreTempText = document.getElementById('coreTempText');
		const wifiText = document.getElementById('wifiText');
		const overlayStatus = document.querySelector('.overlay-status');
		const tempLabel = document.getElementById('tempLabel');
		const swAim = document.getElementById("switchAim");

		let lastFrameTs = performance.now();

		

		function updateFrame(frameBuffer, frameType) {
			switch (frameType) {
				case 1: // thermal image

					const int16Array = new Int16Array(frameBuffer);
					const vals = [];
					for (let i = 0; i < int16Array.length; i++) {
						vals[i] = (int16Array[i] + 19457) / 128.0; // da short storto a float (offset 19457 e 7 bit decimali)
					}

					if (vals.length === 0) throw new Error('No data');
					let max = -Infinity, min = Infinity, maxIndex = 0;
					for (let i = 0; i < vals.length; i++) { const v = vals[i]; if (v > max) { max = v; maxIndex = i; } if (v < min) min = v; }
					const span = max - min || 1;
					lastVals = vals;
					// disegna su canvas
					const imageData = ctx.createImageData(canvas.width, canvas.height);
					const data = imageData.data;
					for (let i = 0; i < vals.length && i < canvas.width * canvas.height; i++) {
						const norm = (vals[i] - min) / span; // 0..1
						const [r, g, b] = thermalColor(norm);
						const di = i * 4;
						data[di] = r;
						data[di + 1] = g;
						data[di + 2] = b;
						data[di + 3] = 255;
					}
					ctx.putImageData(imageData, 0, 0);
					rangeText.textContent = `Range: ${min.toFixed(1)} - ${max.toFixed(1)}`;
					if (lastX > 0 && lastX < canvas.width && lastY > 0 && lastY < canvas.height) {
						tempLabel.textContent = `Temp: ${lastVals[lastY * 32 + lastX].toFixed(1)}°C`;
					}
					break;
				case 2: // pixel classification map
					// i primi 2 byte sono lo short del threshold
					let threshold = ((new Int16Array(frameBuffer, 0, 1))[0] + 19457) / 128.0; // da short storto a float
					rangeText.textContent = `Threshold: ${threshold.toFixed(1)}°C`;
					const byteArray = new Int8Array(frameBuffer, 2); // skip threshold bytes
					const imageData2 = ctx.createImageData(canvas.width, canvas.height);
					const data2 = imageData2.data;
					for (let i = 0; i < byteArray.length && i < canvas.width * canvas.height; i++) {
						const di = i * 4;
						switch (byteArray[i]) {
							case 0: // background
								data2[di] = 0;
								data2[di + 1] = 0;
								data2[di + 2] = 0;
								break;
							case 1: // hot object
								data2[di] = 255;
								data2[di + 1] = 255;
								data2[di + 2] = 255;
								break;
							case 2: // target
								data2[di] = 255;
								data2[di + 1] = 0;
								data2[di + 2] = 0;
								break;
							case 3: // target 
								data2[di] = 0;
								data2[di + 1] = 255;
								data2[di + 2] = 255;
								break;
							default: // unknown
								data2[di] = 128;
								data2[di + 1] = 128;
								data2[di + 2] = 128;
						}
						data2[di + 3] = 255; // non uso trasparenza
					}
					ctx.putImageData(imageData2, 0, 0);
					break;
			}
			// Aggiornamenti dello status
			const now = performance.now();
			const fps = 1000 / (now - lastFrameTs);
			lastFrameTs = now;
			statusText.textContent = 'Status: OK';
			fpsText.textContent = `FPS: ${fps.toFixed(1)}`;
		}

		// Telemetry (core temp & WiFi dBm)
		async function updateTelemetry(telemetryStr) {
			let vals = telemetryStr.trim().split(/;/);
			if (vals.length === 0) throw new Error('No data');
			let coreTemp = vals[0], wifiDb = vals[1], aimState = vals[2];
			coreTempText.textContent = `Core: ${coreTemp}°C`;
			wifiText.textContent = `WiFi: ${wifiDb}`;

			const sw = swAim;
			if (aimState.trim() === "ON") {
				sw.disabled = false;
				sw.classList.remove("switch-undefined");
				sw.checked = true;
			} else if (aimState.trim() === "OFF") {
				sw.disabled = false;
				sw.classList.remove("switch-undefined");
				sw.checked = false;
			} else {
				sw.classList.add("switch-undefined");
				sw.disabled = false;
			}

			// Heap
			const heapFree = parseInt(vals[3]);
			const heapTotal = 327680; // valore fisso
			const heapUsed = heapTotal - heapFree;
			const heapPerc = Math.round((heapUsed / heapTotal) * 100);
			const heapText = document.getElementById('heapText');
			heapText.querySelector('.heap-perc').textContent = `${heapPerc}%`;
			heapText.setAttribute('data-bs-title', `${heapUsed} / ${heapTotal} KB`);
			heapText.querySelector('.progress-bar').style.width = `${heapPerc}%`;
			if (heapPerc < 75) {
				heapText.querySelector('.progress-bar').classList.add('text-bg-primary');
				heapText.querySelector('.progress-bar').classList.remove('text-bg-warning', 'text-bg-danger');
			} else if (heapPerc < 85) {
				heapText.querySelector('.progress-bar').classList.add('text-bg-warning');
				heapText.querySelector('.progress-bar').classList.remove('text-bg-primary', 'text-bg-danger');
			} else {
				heapText.querySelector('.progress-bar').classList.add('text-bg-danger');
				heapText.querySelector('.progress-bar').classList.remove('text-bg-primary', 'text-bg-warning');
			}

			// Reset reason
			const resetReason = vals[4] || "-1";
			let resetCode = reasonValToCode(parseInt(resetReason));
			let resetVerbose = reasonValToText(parseInt(resetReason));
			const resetText = document.querySelector('#resetText');
			const resetTextEl = resetText.querySelector('.reset-status');
			resetTextEl.textContent = `${resetCode}`;
			resetText.setAttribute('data-bs-title', resetVerbose);
			const resetTooltipInstance = bootstrap.Tooltip.getInstance(resetText);
			if (resetTooltipInstance) {
				resetTooltipInstance.setContent({ '.tooltip-inner': resetVerbose });
			}
			if (safeResetReason(parseInt(resetReason))) {
				resetText.classList.remove('text-bg-danger');
				resetText.classList.add('text-bg-info');
			} else {
				resetText.classList.remove('text-bg-info');
				resetText.classList.add('text-bg-danger');
			}
			// Contiguous Heap available (la barra maxContiguousBar mostra la memoria libera ma frammentata, cioè non fa parte del blocco più grande disponibile)
			const maxBlock = parseInt(vals[5]);
			const blockPerc = Math.max(heapPerc, 100 - Math.round((maxBlock / heapTotal) * 100));
			document.getElementById('maxContiguousBar').style.width = `${blockPerc - heapPerc}%`;
			const tooltipInstance = bootstrap.Tooltip.getInstance(heapText);
			if (tooltipInstance) {
				tooltipInstance.setContent({ '.tooltip-inner': `${heapUsed} / ${heapTotal} B Max block: ${maxBlock} B` });
			}	//	il carattere NO-BREAK SPACE obbliga il tooltip a mandare a capo quando voglio io.
		}

		

		// Get impostazione di mira
		fetch("/aim")
			.then(res => res.text())
			.then(state => {
				const sw = swAim;
				if (state.trim() === "ON") {
					sw.disabled = false;
					sw.classList.remove("switch-undefined");
					sw.checked = true;
				} else if (state.trim() === "OFF") {
					sw.disabled = false;
					sw.classList.remove("switch-undefined");
					sw.checked = false;
				} else {
					sw.disabled = false;
				}
			})
			.catch(console.error);

		swAim.addEventListener("change", (event) => {
			const isChecked = event.target.checked;
			if (ws.readyState == WebSocket.OPEN) {
				ws.send(byteToUint8Array([0x7f, 0x01, isChecked ? 1 : 0])); // invia messaggio di cambio stato tramite WebSocket (0x01 = type autoaim, payload  0/1 = off/on)
			} else {
				console.warn("WebSocket not connected, sending aim state via HTTP request");
				fetch("/aim", { // fallback con POST HTTP
					method: "POST",
					body: isChecked ? "ON" : "OFF"
				}).catch(console.error);
			}
		});

		const scaleFactor = canvas.width / canvas.clientWidth;
		console.log("Scale factor:", (1 / scaleFactor).toFixed(3));

		let lastX = -1, lastY = -1;
		canvas.addEventListener('mousemove', (event) => {
			if (canvasPage !== 1) {
				tempLabel.style.opacity = '0';
				return;
			}
			// Coordinate del puntatore sopra al canvas.
			const offsetX = event.offsetX;
			const offsetY = event.offsetY;

			// Scala le coordinate per ottenere il pixel puntato.
			const x = Math.floor(offsetX * scaleFactor);
			const y = Math.floor(offsetY * scaleFactor);
			lastX = x;
			lastY = y;


			if (x < 0 || x >= canvas.width || y < 0 || y >= canvas.height) {
				tempLabel.style.opacity = '0';
				return;
			}
			let value = lastVals[y * 32 + x];
			tempLabel.textContent = `Temp: ${value.toFixed(1)}°C`;
			tempLabel.style.opacity = '1';
			tempLabel.style.left = `${event.clientX + 15}px`;
			tempLabel.style.top = `calc(${event.clientY}px - 1em)`;
		});
		canvas.addEventListener('mouseleave', () => {
			tempLabel.style.opacity = '0';
		});
		canvas.addEventListener('click', (event) => {
			if (ws.readyState !== WebSocket.OPEN && ws.readyState !== WebSocket.CONNECTING) { // se non è connesso, tenta di riconnettersi al WebSocket
				console.log("Reconnecting WebSocket...");
				wsReconnect();
			}

			// Al click, cambio pagina (thermal <-> class map)
			tempLabel.style.opacity = '0';// nascondi label al click (viene rimostrata quando serve nella pagina termica)
			canvasPage = 1 + (canvasPage) % 2; // toggle 1-2
			ws.send(byteToUint8Array([0x7f, 0x03, canvasPage])); // invia messaggio di cambio pagina tramite WebSocket
			ctx.clearRect(0, 0, canvas.width, canvas.height); // svuota il canvas per avere un feedback immediato prima della ricezione del nuovo frame
		});



		

		///// Gestione WebSocket /////

		let connFailedCount = 0;//se fallisce 3 volte senza mai connettersi, smette di tentare


		function wsReconnect() {
			ws = new WebSocket(`ws://${location.host}/ws`); // tenta di riconnettersi
			ws.onopen = () => {
				console.log("WebSocket connected");
				canvas.style.borderColor = ""; // colore default
				statusText.textContent = "Status: WS connected";
				connFailedCount = 0;
			};
			ws.onclose = () => {
				console.log("WebSocket disconnected");
				canvas.style.borderColor = "#830000"; // cambia colore bordo a rosso scuro
				statusText.textContent = "Status: WS disconnected";
				fpsText.textContent = "FPS: --";
				connFailedCount++;
				setTimeout(() => {
					if (ws.readyState !== WebSocket.OPEN && ws.readyState !== WebSocket.CONNECTING && connFailedCount < 2) {
						console.log("Reconnecting WebSocket...");
						wsReconnect();
					}
				}, 3000); // tenta di riconnettersi dopo 3 secondi
			};
			ws.onerror = (error) => {
				connFailedCount++;
				console.error("WebSocket error:", error);
				canvas.style.borderColor = "#830000"; // cambia colore bordo a rosso scuro
				statusText.textContent = "Status: WS disconnected";
				fpsText.textContent = "FPS: --";
				setTimeout(() => {
					if (ws.readyState !== WebSocket.OPEN && ws.readyState !== WebSocket.CONNECTING && connFailedCount < 2) {
						console.log("Reconnecting WebSocket...");
						wsReconnect();
					}
				}, 3000); // tenta di riconnettersi dopo 3 secondi
			}		
			ws.onmessage = async (event) => {
				let data = event.data;
				if (!(data instanceof Blob)) {
					console.error('Received non-binary message');
					return; // se non è un messaggio binario, ignoro
				}
				if (data.size < 3) {
					console.error('Received too small binary message');
					return; // ignora messaggi troppo piccoli (<3 byte, header + type + almeno 1 byte di payload)
				}
				// Convert the Blob to an ArrayBuffer
				data = await data.arrayBuffer();
				let int8Array = new Uint8Array(data, 0, 2);
				if (int8Array[0] !== 0x7f) {
					console.error('Received message with invalid header');
					return; // ignore invalid header
				}
				let msgType = int8Array[1];
				switch (msgType) {
					case 1:
						updateFrame(data.slice(4), new Int16Array(data, 2, 1)[0]); // skip header bytes + type short
						break;
					case 2:
						updateTelemetry(new TextDecoder().decode(data.slice(2))); // rimuovi header e tipo
						break;
				}
			};
		}
	</script>
</body>

</html>
)rawliteral";

const char *utilsjs PROGMEM = R"rawliteral(
/*
    Utility functions for ESP32 sketches (codice statico condiviso tra le pagine)
*/

function thermalColor(value) {
    value = Math.max(0, Math.min(1, value));
    let r = 0, g = 0, b = 0;
    if (value < 0.33) {
        const t = value / 0.33; // black -> blue
        b = Math.round(255 * t);
    } else if (value < 0.66) {
        const t = (value - 0.33) / 0.33; // blue -> red
        r = Math.round(255 * t);
        b = Math.round(255 * (1 - t));
    } else {
        const t = (value - 0.66) / 0.34; // red -> white
        r = 255;
        g = Math.round(255 * t);
        b = Math.round(255 * t);
    }
    return [r, g, b];
}

//////////////////Reset reason decoding ////////////////////////
// Reset statuses from esp_system.h
function reasonValToCode(val) {
    switch (val) {
        case 0: return "RST_UNKNOWN";       	/**<0,  Reset reason can not be determined*/
        case 1: return "RST_POWERON";       	/**<1,  Reset due to power-on event*/
        case 2: return "RST_EXT";           	/**<2,  Reset by external pin (not applicable for ESP32)*/
        case 3: return "RST_SW";            	/**<3,  Software reset via esp_restart*/
        case 4: return "RST_PANIC";         	/**<4,  Software reset due to exception/panic*/
        case 5: return "RST_INT_WDT";      	/**<5,  Reset (software or hardware) due to interrupt watchdog*/
        case 6: return "RST_TASK_WDT";    	/**<6,  Reset due to task watchdog*/
        case 7: return "RST_WDT";         	/**<7,  Reset due to other watchdogs*/
        case 8: return "RST_DEEPSLEEP";  	/**<8,  Reset after exiting deep sleep mode*/
        case 9: return "RST_BROWNOUT";  		/**<9,  Brownout reset (software or hardware)*/
        case 10: return "RST_SDIO";       	/**<10, Reset over SDIO*/
        case 11: return "RST_USB";        	/**<11, Reset by USB peripheral*/
        case 12: return "RST_JTAG";      	/**<12, Reset by JTAG*/
        case 13: return "RST_EFUSE";     	/**<13, Reset due to efuse error*/
        case 14: return "RST_PWR_GLITCH"; 	/**<14, Reset due to power glitch detected*/
        case 15: return "RST_CPU_LOCKUP"; 	/**<15, Reset due to CPU lock up (double exception)*/
        default: return "NO_MEAN";       		/** Reset id not know */

    }
}
function reasonValToText(val) {
    switch (val) {
        case 0: return "Reset reason can not be determined";
        case 1: return "Reset due to power-on event";
        case 2: return "Reset by external pin";
        case 3: return "Software reset via esp_restart";
        case 4: return "Software reset due to exception/panic";
        case 5: return "Reset (software or hardware) due to interrupt watchdog";
        case 6: return "Reset due to task watchdog";
        case 7: return "Reset due to other watchdogs";
        case 8: return "Reset after exiting deep sleep mode";
        case 9: return "Brownout reset (software or hardware)";
        case 10: return "Reset over SDIO (What?)";
        case 11: return "Reset by USB peripheral";
        case 12: return "Reset by JTAG";
        case 13: return "Reset due to efuse error";
        case 14: return "Reset due to power glitch detected";
        case 15: return "Reset due to CPU lock up (double exception)";
        default: return "Reset id not know";
    }
}
function safeResetReason(val) {
    switch (val) {
        case 1:
        case 2:
        case 3:
        case 8:
        case 11:
        case 12: return true;
        default: return false;
    }
}
/////////////////////////////////////////////////////////////////

function byteToUint8Array(byteArray) { // converte array di byte in Uint8Array (copia i valori in un array appena generato della dimensione giusta)
    var uint8Array = new Uint8Array(byteArray.length);
    for (var i = 0; i < uint8Array.length; i++) {
        uint8Array[i] = byteArray[i];
    }
    return uint8Array;
}
)rawliteral";

const char *serialPage PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">

<head>
	<meta charset="UTF-8" />
	<meta name="viewport" content="width=device-width, initial-scale=1" />
	<title>6x6 Button Matrix</title>
	<!-- Bootstrap CSS -->
	<link href="https://cdn.jsdelivr.net/npm/bootstrap@5.3.3/dist/css/bootstrap.min.css" rel="stylesheet"
		integrity="sha384-QWTKZyjpPEjISv5WaRU9OFeRpok6YctnYmDr5pNlyT2bRjXh0JMhjY6hW+ALEwIH" crossorigin="anonymous">
	<style>
		body {
			min-height: 100vh;
			padding-top: 56px;
			/* navbar height */
			background: #0d1117;
			/* dark theme */
			color: #f8f9fa;
			font-family: system-ui, Arial, sans-serif;
		}

		.main-wrapper {
			min-height: calc(100vh - 56px);
		}

		span a {
			color: inherit;
			/* blue colors for links too */
			text-decoration: inherit;
			/* no underline */
		}

		.msgVerbose {
			color: #8b949e;
		}

		.msgDebug {
			color: #c9d1d9;
		}

		.msgInfo {
			color: #79c0ff;
		}

		.msgWarn {
			color: #ffab70;
		}

		.msgError {
			color: #ff7b72;
		}


		#settingsContainer {
			user-select: none;
			-webkit-user-select: none;
			/* Safari fa il diverso e non supporta user-select 😡 */
			position: sticky;
			width: 0;
			height: 0;
			/* set height */
			top: 0;
			/* stick to the top */
			right: 0;
			/* align to right edge */
			margin-left: auto;
			/* push it to the right if it's inline-block */
			display: block;
			/* ensures margin-left:auto works */
			border: none;
			overflow: visible;
		}

		.settingsPanel {
			position: relative;
			width: 180px;
			right: 180px;
			/* background: blue; */
			display: none;
			padding: 1em;
			cursor: default;
			z-index: 10;
			border: 2px solid#51575e !important;
		}

		.settingsBtnHB {
			position: relative;
			top: 0;
			right: 50px;
			width: 50px;
			height: 50px;
			/* background: red; */
			z-index: 10;
			font-size: 40px;
		}

		.settingsBtnHB:hover+.settingsPanel,
		.settingsPanel:hover {
			display: block;
			opacity: 100%;
		}


		.settingsBtnHB:hover {
			width: 90px;
			right: 90px;
		}


		.settingsBtn {
			position: absolute;
			width: 50px;
			height: 50px;
			right: 0;
			z-index: 11;

			font-size: 35px;
			cursor: pointer;
		}

		.mstyle {
			border-radius: 6px;
			border: 1px solid #30363d;
			background: linear-gradient(#1f242b, #161b22);
			color: #e6edf3;
		}

		.thin-button {
			padding: 0;
			margin-top: 0.5em;
		}

		.transparent {
			opacity: 0;
			display: block;
		}
	</style>
	<style id="msgDynamicStyles"></style>
</head>

<body class="d-flex flex-column" data-bs-theme="dark">
	<!-- Sticky Status / Nav Bar -->
	<nav class="navbar bg-dark fixed-top shadow-sm py-2 px-3">
		<span class="navbar-brand mb-0 h6"><a href="/">Self aiming laser turret</a></span>
		<div class="d-flex gap-3 small">
			<span id="heapText" class="badge text-bg-secondary status-badge" data-bs-toggle="tooltip"
				data-bs-title="0 / 368000 B" data-bs-placement="bottom" data-bs-animation="false">
				Heap: <span class="heap-perc">--</span>

				<div class="progress" style="display:inline-flex; width:100px; height:7px;">
					<div id="heapProgressBar" class="progress-bar" role="progressbar" style="width:0; height:100%;">
					</div>

					<div id="maxContiguousBar" class="progress-bar" role="progressbar"
						style="opacity: 30%;width:0; height:100%;">
					</div>
				</div>

			</span>
			<span id="resetText" class="badge text-bg-info status-badge" data-bs-toggle="tooltip" data-bs-title=" "
				data-bs-placement="bottom" data-bs-animation="false">
				Last Reset: <span class="reset-status">--</span>
			</span>
			<span id="coreTempText" class="badge text-bg-primary status-badge">Core: --°C</span>
			<span id="wifiText" class="badge text-bg-success status-badge">WiFi: -- </span>
		</div>
	</nav>
	<div readonly class="main-wrapper container py-2" id="consoleTextArea" style="
    border: 1px solid;
    margin-top: 30px;
	min-height: calc(100vh - 56px - 60px);
	max-height: calc(100vh - 56px - 60px);
	border-radius: 8px;
	box-shadow: 0 0 16px rgba(0,0,0,.6);
	background: #161b22;
	resize: none;
	overflow-y: scroll;
	font-family: monospace;
	position: relative;
	">

		<div id="settingsContainer">
			<div class="settingsBtnHB">
				<div class="settingsBtn mstyle">⚙️</div>
			</div>
			<div class="settingsPanel mstyle">
				<b>Settings Panel</b>
				<br><input class="form-check-input" type="checkbox" role="switch" id="showVerboseCheckbox"
					onchange="updateHiddenMessages()"> <label for="showVerboseCheckbox"> Hide Verbose</label>
				<br><input class="form-check-input" type="checkbox" role="switch" id="showDebugCheckbox"
					onchange="updateHiddenMessages()"> <label for="showDebugCheckbox"> Hide Debug</label>
				<br><input class="form-check-input" type="checkbox" role="switch" id="showInfoCheckbox"
					onchange="updateHiddenMessages()"> <label for="showInfoCheckbox"> Hide Info</label>
				<br><input class="form-check-input" type="checkbox" role="switch" id="showWarnCheckbox"
					onchange="updateHiddenMessages()"> <label for="showWarnCheckbox"> Hide Warn</label>
				<br><input class="form-check-input" type="checkbox" role="switch" id="showErrorCheckbox"
					onchange="updateHiddenMessages()"> <label for="showErrorCheckbox"> Hide Error</label>
				<br><button class="btn btn-info w-100 thin-button" onclick="clearConsole()">Clear console</button>
				<br><button class="btn btn-tertiary w-100 thin-button" onclick="downScroll()"
					style="border: 1px solid gray;">Go to the end</button>
			</div>
		</div>
		<div id="msgsContainer">
		</div>

	</div>

	<script src="utils.js"></script>

	<!-- Bootstrap JS -->
	<script src="https://cdn.jsdelivr.net/npm/bootstrap@5.3.3/dist/js/bootstrap.bundle.min.js"
		integrity="sha384-YvpcrYf0tY3lHB60NNkmXc5s9fDVZLESaAA55NDzOxhy9GkcIdslK1eN7N6jIeHz"
		crossorigin="anonymous"></script>

	<script>
		//Tooltip initialization
		const tooltipTriggerList = document.querySelectorAll('[data-bs-toggle="tooltip"]')
		const tooltipList = [...tooltipTriggerList].map(tooltipTriggerEl => new bootstrap.Tooltip(tooltipTriggerEl))

		let ws;
		wsReconnect();

		function appendLogMessage(text) {
			let mc = document.getElementById('msgsContainer');
			let ta = document.getElementById('consoleTextArea');
			// Allow small tolerance to handle zoom/rounding
			let shouldScroll = (ta.scrollTop + ta.clientHeight) >= (ta.scrollHeight - 2);

			const timeStr = (new Date()).toISOString().substring(11, 23);
			const el = document.createElement('div');
			el.textContent = `[${timeStr}]${text}`;
			if (text.startsWith("[DEBUG]")) {
				el.className = "msgDebug";
			} else if (text.startsWith("[INFO]")) {
				el.className = "msgInfo";
			} else if (text.startsWith("[WARN]")) {
				el.className = "msgWarn";
			} else if (text.startsWith("[ERROR]")) {
				el.className = "msgError";
			} else if (text.startsWith("[VERBOSE]")) {
				el.className = "msgVerbose";
			} else {
				el.className = "msgDebug"; // default to debug
			}

			mc.append(el);

			if (shouldScroll) {
				ta.scrollTop = ta.scrollHeight;
			}
		}

		function updateHiddenMessages() {
			let ta = document.getElementById('consoleTextArea');

			let shouldScroll = (ta.scrollTop + ta.clientHeight) >= (ta.scrollHeight - 2); //is at the bottom before change

			let hideVerbose = document.getElementById('showVerboseCheckbox').checked;
			let hideDebug = document.getElementById('showDebugCheckbox').checked;
			let hideInfo = document.getElementById('showInfoCheckbox').checked;
			let hideWarn = document.getElementById('showWarnCheckbox').checked;
			let hideError = document.getElementById('showErrorCheckbox').checked;

			let dyncss = document.getElementById('msgDynamicStyles');

			dyncss.innerHTML = `
                ${hideVerbose ? ".msgVerbose { display: none;}\n " : ""}
				${hideDebug ? ".msgDebug { display:  none;}\n " : ""}
				${hideInfo ? ".msgInfo { display: none;}\n " : ""}
				${hideWarn ? ".msgWarn { display: none;}\n " : ""}
				${hideError ? ".msgError { display: none;}\n " : ""}
			`;

			if (shouldScroll) { // if was at the bottom, force it back at the bottom
				ta.scrollTop = ta.scrollHeight;
			}
		}

		function clearConsole() {
			let ta = document.getElementById('msgsContainer');
			ta.innerText = "";
		}

		const btn = document.getElementsByClassName('settingsBtnHB')[0];
		const btnAncestor = document.querySelector('#settingsContainer');
		const container = document.querySelector('#consoleTextArea');
		const settingsBody = document.querySelector('.settingsPanel');

		let offsetY = 0;
		let isDragging = false;

		// --- Helper function to get vertical position ---
		function getY(e) {
			return e.touches ? e.touches[0].clientY : e.clientY;
		}

		// --- Start dragging ---
		function startDrag(e) {
			isDragging = true;
			offsetY = getY(e) - btn.getBoundingClientRect().top;
			settingsBody.classList.add('transparent');
			//e.preventDefault(); // prevent text selection or scrolling
		}

		// --- Dragging ---
		function onDrag(e) {
			if (!isDragging) return;

			const containerRect = container.getBoundingClientRect();
			let newTop = getY(e) - containerRect.top - offsetY - 10;

			// Constrain within container
			newTop = Math.max(0, Math.min(newTop, container.clientHeight - btnAncestor.scrollHeight - 15));
			btnAncestor.style.top = newTop + 'px';
			e.preventDefault(); // prevent text selection or scrolling
		}

		// --- Stop dragging ---
		function stopDrag() {
			isDragging = false;
			settingsBody.classList.remove('transparent');
		}

		// --- Mouse events ---
		btn.addEventListener('mousedown', startDrag);
		document.addEventListener('mousemove', onDrag);
		document.addEventListener('mouseup', stopDrag);

		// --- Touch events ---
		btn.addEventListener('touchstart', startDrag, { passive: false });
		document.addEventListener('touchmove', onDrag, { passive: false });
		document.addEventListener('touchend', stopDrag);


		function downScroll() {
			let ta = document.getElementById('consoleTextArea');
			ta.scrollTop = ta.scrollHeight;
		}
		///// Gestione WebSocket /////

		let connFailedCount = 0;//se fallisce 3 volte senza mai connettersi, smette di tentare

		function wsReconnect() {
			let ta = document.getElementById('consoleTextArea');
			ws = new WebSocket(`ws://${location.host}/ws`); // tenta di riconnettersi
			ws.onopen = () => {
				console.log("WebSocket connected");
				ta.style.borderColor = ""; // colore default
				connFailedCount = 0;
			};
			ws.onclose = () => {
				console.log("WebSocket disconnected");
				ta.style.borderColor = "#830000"; // cambia colore bordo a rosso scuro
				connFailedCount++;
				setTimeout(() => {
					if (ws.readyState !== WebSocket.OPEN && ws.readyState !== WebSocket.CONNECTING && connFailedCount < 2) {
						console.log("Reconnecting WebSocket...");
						wsReconnect();
					}
				}, 3000); // tenta di riconnettersi dopo 3 secondi
			};
			ws.onerror = (error) => {
				connFailedCount++;
				console.error("WebSocket error:", error);
				ta.style.borderColor = "#830000"; // cambia colore bordo a rosso scuro
				setTimeout(() => {
					if (ws.readyState !== WebSocket.OPEN && ws.readyState !== WebSocket.CONNECTING && connFailedCount < 2) {
						console.log("Reconnecting WebSocket...");
						wsReconnect();
					}
				}, 3000); // tenta di riconnettersi dopo 3 secondi
			}
			ws.onmessage = async (event) => {
				let data = event.data;
				if (!(data instanceof Blob)) {
					console.error('Received non-binary message');
					return; // se non è un messaggio binario, ignoro
				}
				if (data.size < 3) {
					console.error('Received too small binary message');
					return; // ignora messaggi troppo piccoli (<3 byte, header + type + almeno 1 byte di payload)
				}
				// Convert the Blob to an ArrayBuffer
				data = await data.arrayBuffer();
				let int8Array = new Uint8Array(data, 0, 2);
				if (int8Array[0] !== 0x7f) {
					console.error('Received message with invalid header');
					return; // ignore invalid header
				}
				let msgType = int8Array[1];
				switch (msgType) {
					case 1:
						// frame, ignorato nella pagina seriale
						break;
					case 2:
						updateTelemetry(new TextDecoder().decode(data.slice(2))); // rimuovi header e tipo
						break;
					case 3:
						appendLogMessage(new TextDecoder().decode(data.slice(2))); // aggiungi messaggio di log alla console web
						break;
				}
			};
		}

		async function updateTelemetry(telemetryStr) {
			let vals = telemetryStr.trim().split(/;/);
			if (vals.length === 0) throw new Error('No data');
			let coreTemp = vals[0], wifiDb = vals[1], aimState = vals[2];
			coreTempText.textContent = `Core: ${coreTemp}°C`;
			wifiText.textContent = `WiFi: ${wifiDb}`;

			// Heap
			const heapFree = parseInt(vals[3]);
			const heapTotal = 327680; // valore fisso
			const heapUsed = heapTotal - heapFree;
			const heapPerc = Math.round((heapUsed / heapTotal) * 100);
			const heapText = document.getElementById('heapText');
			heapText.querySelector('.heap-perc').textContent = `${heapPerc}%`;
			heapText.setAttribute('data-bs-title', `${heapUsed} / ${heapTotal} KB`);
			heapText.querySelector('.progress-bar').style.width = `${heapPerc}%`;
			if (heapPerc < 75) {
				heapText.querySelector('.progress-bar').classList.add('text-bg-primary');
				heapText.querySelector('.progress-bar').classList.remove('text-bg-warning', 'text-bg-danger');
			} else if (heapPerc < 85) {
				heapText.querySelector('.progress-bar').classList.add('text-bg-warning');
				heapText.querySelector('.progress-bar').classList.remove('text-bg-primary', 'text-bg-danger');
			} else {
				heapText.querySelector('.progress-bar').classList.add('text-bg-danger');
				heapText.querySelector('.progress-bar').classList.remove('text-bg-primary', 'text-bg-warning');
			}

			// Reset reason
			const resetReason = vals[4] || "-1";
			let resetCode = reasonValToCode(parseInt(resetReason));
			let resetVerbose = reasonValToText(parseInt(resetReason));
			const resetText = document.querySelector('#resetText');
			const resetTextEl = resetText.querySelector('.reset-status');
			resetTextEl.textContent = `${resetCode}`;
			resetText.setAttribute('data-bs-title', resetVerbose);
			const resetTooltipInstance = bootstrap.Tooltip.getInstance(resetText);
			if (resetTooltipInstance) {
				resetTooltipInstance.setContent({ '.tooltip-inner': resetVerbose });
			}
			if (safeResetReason(parseInt(resetReason))) {
				resetText.classList.remove('text-bg-danger');
				resetText.classList.add('text-bg-info');
			} else {
				resetText.classList.remove('text-bg-info');
				resetText.classList.add('text-bg-danger');
			}
			// Contiguous Heap available (la barra maxContiguousBar mostra la memoria libera ma frammentata, cioè non fa parte del blocco più grande disponibile)
			const maxBlock = parseInt(vals[5]);
			const blockPerc = Math.max(heapPerc, 100 - Math.round((maxBlock / heapTotal) * 100));
			document.getElementById('maxContiguousBar').style.width = `${blockPerc - heapPerc}%`;
			const tooltipInstance = bootstrap.Tooltip.getInstance(heapText);
			if (tooltipInstance) {
				tooltipInstance.setContent({ '.tooltip-inner': `${heapUsed} / ${heapTotal} B Max block: ${maxBlock} B` });
			}	//	il carattere NO-BREAK SPACE obbliga il tooltip a mandare a capo quando voglio io.
		}
	</script>
</body>

</html>
)rawliteral";
