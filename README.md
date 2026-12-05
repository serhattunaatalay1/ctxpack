# ctxpack

Single-file C++17 CLI that extracts compact symbol maps or whitespace-compacted context packs from source trees for LLM prompts. Zero external dependencies.

## Modes

- `--mode map`: Extracts file paths and line-numbered top-level declarations (classes, structs, functions, imports, headings) across Python, C/C++, TypeScript/JavaScript, Rust, Go, Markdown, and LaTeX.
- `--mode compact`: Removes standalone comment lines and redundant blank lines while preserving executable code.
- `--mode full`: Concatenates source files while skipping `.git`, `node_modules`, build directories, binaries, and files over 2 MB.

## Benchmark

Measured on a 131-file repository (Python, C++, Markdown, LaTeX):

| Mode | Raw Tokens (est.) | Output Tokens (est.) | Reduction | Time |
|---|---:|---:|---:|---:|
| `full` | 446,913 | 448,156 | — | 29.9 ms |
| `compact` | 446,913 | 379,565 | 15.1% | 29.6 ms |
| `map` | 446,913 | 31,809 | 92.9% | 22.6 ms |

## Build & Usage

```bash
make
./ctxpack /path/to/repo --mode map
./ctxpack /path/to/repo --mode compact --max-tokens 16000 --out context.txt
./ctxpack /path/to/repo --mode map --stats
```

## License

MIT. See [LICENSE](LICENSE).
