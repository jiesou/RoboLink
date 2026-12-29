import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { homedir } from "node:os";
import { join } from "node:path";

export const state = process.env.ROBOLINK_STATE_DIR ?? join(homedir(), ".local/state/robolink-cli");
export const configPath = process.env.ROBOLINK_CONFIG ?? join(state, "mcporter.json");
const version = process.env.ROBOLINK_MCPORTER_VERSION ?? "0.18.0";
const mcporterDir = join(state, "mcporter");
const mcporterEntry = join(mcporterDir, "node_modules/mcporter/dist/index.js");

export function writeConfig() {
  mkdirSync(state, { recursive: true });
  writeFileSync(
    configPath,
    JSON.stringify(
      {
        imports: [],
        mcpServers: {
          robolink: {
            command: "bash",
            args: [
              "-c",
              'socat STDIO OPEN:"$(ls /dev/serial/by-id/usb-RoboLink_* | head -1)",raw,echo=0,b115200',
            ],
          },
        },
      },
      null,
      2,
    ) + "\n",
  );
}

export async function loadMcporter() {
  let installed = "";
  try {
    installed = JSON.parse(readFileSync(join(mcporterDir, "node_modules/mcporter/package.json"), "utf8")).version;
  } catch {}
  if (!existsSync(mcporterEntry) || installed !== version) {
    mkdirSync(mcporterDir, { recursive: true });
    const result = spawnSync("bun", ["add", `mcporter@${version}`], { cwd: mcporterDir, stdio: "inherit" });
    if (result.status !== 0) throw new Error("bun add mcporter failed");
  }
  return import(mcporterEntry);
}
