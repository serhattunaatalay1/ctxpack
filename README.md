<div align="center">

# 📦 ctxpack

### Ultra-Fast, Zero-Dependency C++17 Codebase Context & Token Compressor for AI Coding Agents

[![License: MIT](https://img.shields.io/badge/License-MIT-emerald.svg)](LICENSE)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C.svg)](ctxpack.cpp)
[![Dependencies: Zero](https://img.shields.io/badge/Dependencies-Zero-10b981.svg)](ctxpack.cpp)

</div>

---

Stop burning 200K+ tokens dumping entire repositories into Claude, Gemini, Cursor, or ChatGPT.
**`ctxpack`** is a single-file C++17 binary (zero external dependencies) that compresses an entire codebase into a clean, LLM-ready context pack in **milliseconds**.

## Verified Benchmark (131-File Mixed Python/C++/Markdown/LaTeX Repo)

| Mode | Description | Raw Tokens | Packed Tokens | **Tokens Saved** | Time |
|---|---|---:|---:|---:|---:|
| `--mode full` | Clean repo pack (auto-skips `.git`, `node_modules`, binaries) | ~446,913 | ~448,156 | — | 29.9 ms |
| `--mode compact` | Strips comments & extra whitespace (lossless executable code) | ~446,913 | ~379,565 | **15.1%** | 29.6 ms |
| **`--mode map`** | **Repo symbol map: line-numbered classes, functions, structs, imports** | ~446,913 | **~31,809** | **92.9%** | **22.6 ms** |

## Supported Languages
Python (`.py`), C/C++ (`.c`, `.cpp`, `.h`, `.hpp`), TypeScript/JavaScript (`.ts`, `.tsx`, `.js`, `.jsx`), Rust (`.rs`), Go (`.go`), Markdown (`.md`), LaTeX (`.tex`), and more.

## Quickstart

```bash
git clone https://github.com/serhattunaatalay1/ctxpack.git
cd ctxpack
make

# Copy an entire repo's symbol map (92% fewer tokens!) straight to clipboard:
./ctxpack /path/to/your/repo --mode map | wl-copy   # or pbcopy on macOS

# Compact mode with strict token budget:
./ctxpack /path/to/your/repo --mode compact --max-tokens 16000 --out context.txt

# Check token savings without printing:
./ctxpack /path/to/your/repo --mode map --stats
```

## License
MIT © 2026 Serhat Tuna Atalay
