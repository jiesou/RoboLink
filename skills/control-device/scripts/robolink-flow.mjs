import { configPath, loadMcporter, writeConfig } from "./robolink-config.mjs";

writeConfig();
const { createRuntime } = await loadMcporter();

const step = Number(process.argv[2] ?? 200);
const refs = ["Y0", "Y1", "Y2", "Y3"];

const runtime = await createRuntime({ configPath });
const call = (name, args) => runtime.callTool("robolink", name, { args, timeoutMs: 2000 });
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

let stopping = false;
async function shutdown() {
  if (stopping) return;
  stopping = true;
  setTimeout(() => process.exit(0), 3000);
  runtime.close().catch(() => {});
  try {
    const fresh = await createRuntime({ configPath });
    for (const ref of refs) {
      await fresh.callTool("robolink", "set_channel", { args: { ref, on: false }, timeoutMs: 2000 }).catch(() => {});
    }
    await fresh.close().catch(() => {});
  } catch {}
  process.exit(0);
}
process.on("SIGINT", shutdown);
process.on("SIGTERM", shutdown);

let activeY = null;
try {
  for (let index = 0; !stopping; ++index) {
    const ref = refs[index % refs.length];
    if (activeY && activeY !== ref) await call("set_channel", { ref: activeY, on: false });
    await call("set_channel", { ref, on: true });
    activeY = ref;
    await call("indicate", { refs: [ref], duration_ms: step });
    console.log(ref);
    await sleep(step);
  }
} catch (error) {
  if (!stopping) console.error("flow stopped:", error?.message ?? error);
  await shutdown();
}
