import { configPath, loadMcporter, writeConfig } from "./robolink-config.mjs";

writeConfig();
const { createRuntime } = await loadMcporter();

const port = Number(process.env.ROBOLINK_WEB_PORT ?? 8787);
let runtime = null;
let snapshot = null;
let online = false;
let lastUpdate = 0;

async function poll() {
  try {
    if (!runtime) runtime = await createRuntime({ configPath });
    const result = await runtime.callTool("robolink", "get_channels", { args: {}, timeoutMs: 2000 });
    snapshot = JSON.parse(result.content[0].text);
    online = true;
    lastUpdate = Date.now();
  } catch {
    online = false;
    if (runtime) runtime.close().catch(() => {});
    runtime = null;
  }
}

async function loop() {
  await poll();
  setTimeout(loop, online ? 300 : 2000);
}
loop();

async function setChannel(ref, on) {
  if (!online || !runtime) return Response.json({ error: "offline" }, { status: 503 });
  try {
    const result = await runtime.callTool("robolink", "set_channel", {
      args: { ref, on },
      timeoutMs: 2000,
    });
    await poll();
    return Response.json({ result: JSON.parse(result.content[0].text) });
  } catch (error) {
    return Response.json({ error: String(error?.message ?? error) }, { status: 500 });
  }
}

const page = `<!doctype html>
<meta charset="utf-8">
<title>RoboLink</title>
<style>
  body { background: #111; color: #eee; font: 14px system-ui; margin: 24px; }
  h1 { font-size: 18px; margin: 0 0 4px; }
  #status { color: #888; margin-bottom: 16px; }
  .row { display: flex; gap: 10px; margin-bottom: 12px; }
  .box { width: 120px; padding: 10px; border-radius: 8px; background: #1c1c1c; cursor: default; }
  .box.y { cursor: pointer; }
  .box.on { background: #33402a; }
  .box.high { background: #1f3340; }
  .box.warn { outline: 2px solid #d44; }
  .ref { font-weight: 600; font-size: 16px; }
  .state { font-size: 18px; margin: 4px 0; }
  .val { color: #999; font-size: 12px; }
</style>
<h1>RoboLink</h1>
<div id="status">-</div>
<div class="row" id="outputs"></div>
<div class="row" id="inputs"></div>
<script>
const outputs = ["Y0", "Y1", "Y2", "Y3"];
const inputs = ["X0", "X1", "X2", "X3", "X4"];
const boxes = {};
function makeBox(parent, ref) {
  const box = document.createElement("div");
  box.className = "box " + (parent.id === "outputs" ? "y" : "x");
  box.innerHTML = '<div class="ref">' + ref + '</div><div class="state">-</div><div class="val"></div>';
  parent.appendChild(box);
  boxes[ref] = box;
  if (parent.id === "outputs") {
    box.onclick = () => {
      const on = !box.classList.contains("on");
      fetch("/set_channel?ref=" + ref + "&on=" + on, { method: "POST" });
    };
  }
}
for (const ref of outputs) makeBox(document.getElementById("outputs"), ref);
for (const ref of inputs) makeBox(document.getElementById("inputs"), ref);

async function tick() {
  try {
    const s = await fetch("/state").then((r) => r.json());
    document.getElementById("status").textContent = s.online
      ? "online · " + new Date(s.lastUpdate).toLocaleTimeString()
      : "offline";
    for (const o of s.outputs ?? []) {
      const box = boxes[o.ref];
      box.classList.toggle("on", o.on);
      box.classList.toggle("warn", !!o.overcurrent_warn);
      box.querySelector(".state").textContent = o.on ? "ON" : "off";
      box.querySelector(".val").textContent = o.mv + " mV · " + o.ma + " mA";
    }
    for (const i of s.inputs ?? []) {
      const box = boxes[i.ref];
      box.classList.toggle("high", !!i.is_high);
      if (i.adc_value !== undefined) {
        box.querySelector(".state").textContent = i.adc_value;
        box.querySelector(".val").textContent = "~" + i.mv_reference_only + " mV";
      } else {
        box.querySelector(".state").textContent = i.is_high ? "HIGH" : "low";
        box.querySelector(".val").textContent = "";
      }
    }
  } catch {
    document.getElementById("status").textContent = "offline";
  }
}
setInterval(tick, 300);
tick();
</script>`;

Bun.serve({
  port,
  idleTimeout: 30,
  async fetch(request) {
    const url = new URL(request.url);
    if (url.pathname === "/state") {
      return Response.json({ online, lastUpdate, outputs: snapshot?.outputs ?? [], inputs: snapshot?.inputs ?? [] });
    }
    if (url.pathname === "/set_channel" && request.method === "POST") {
      return setChannel(url.searchParams.get("ref"), url.searchParams.get("on") === "true");
    }
    return new Response(page, { headers: { "content-type": "text/html; charset=utf-8" } });
  },
});

console.log(`RoboLink web: http://localhost:${port}`);
