#!/usr/bin/env python3
# Copied into a project's scripts/: run the command for a label at the project root
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def run(label):
    path = ROOT / ".vscode" / "tasks.json"
    if not path.exists():
        print(f"no {path}; write the {label} task in .vscode/tasks.json first", file=sys.stderr)
        return 2
    try:
        tasks = json.loads(path.read_text(encoding="utf-8")).get("tasks", [])
    except json.JSONDecodeError:
        print(f"{path} is not valid JSON; write each task command as one plain line", file=sys.stderr)
        return 2
    for task in tasks:
        if task.get("label") != label:
            continue
        command = str(task.get("command") or "")
        if not command:
            print(f"task {label} has no command; nothing to run", file=sys.stderr)
            return 2
        if "${input:" in command:
            print(f"task {label} is an extension stub; write the real command in, or run the toolchain command directly", file=sys.stderr)
            return 2
        try:
            cwd = str((task.get("options") or {}).get("cwd") or ROOT).replace("${workspaceFolder}", str(ROOT))
            return subprocess.run(command.replace("${workspaceFolder}", str(ROOT)), shell=True, cwd=cwd).returncode
        except KeyboardInterrupt:
            return 130
    print(f"no {label} task in {path}; write the build/upload/monitor tasks first", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(run(sys.argv[1] if len(sys.argv) > 1 else "build"))
