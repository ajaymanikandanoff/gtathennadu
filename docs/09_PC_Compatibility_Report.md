# 09 – PC Compatibility Report
| Item | Result |
|---|---|
| OS | Windows 11 Home Single Language, build 26300 (64-bit) |
| CPU | Intel Core i7-13620H, 10 cores / 16 threads |
| GPU (main) | NVIDIA GeForce RTX 4050 Laptop (driver 32.0.16.1091). Windows reports 4 GB due to a reporting limit; this chip normally has **6 GB** – to be confirmed with nvidia-smi |
| GPU (integrated) | Intel UHD Graphics (must make sure UE uses the RTX, not this one) |
| RAM | 15.6 GB |
| Storage | 477 GB NVMe SSD. C: 29.7 GB free, **D: 228.6 GB free** |
| DirectX | DX12-capable (RTX 4050) |

## Classification: **MINIMUM development capability (upper end)**
- RAM (16 GB) is the main limit; Epic recommends 32 GB for large UE5 projects. Editor will work but large open worlds, MetaHuman and shader compiles will be slow and may swap.
- 6 GB VRAM is tight for Lumen + Nanite + large worlds.
- CPU and SSD are good.

## Consequences for the project (honest expectations)
- Work in **small maps / sub-levels**, not the whole world at once. Use World Partition from the start.
- Develop at 1080p, "Medium/High" scalability, **Lumen/virtual shadow maps off or on Medium** while editing; use baked or simple lighting early; DLSS where available.
- No promise of 4K or high FPS. Targets to *test*, not promise: 1080p at ~30–60 FPS on Medium in the packaged vertical slice.
- Recommended: RAM upgrade to 32 GB, keep laptop plugged in, high-performance power mode.
- Final player minimum spec will be set only after packaged-build testing.
