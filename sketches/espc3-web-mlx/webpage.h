 /**
  La pagina web è in un file a parte per evitare confusione nel codice.
 */
// HTML home page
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