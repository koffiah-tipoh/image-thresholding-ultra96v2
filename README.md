# Image Thresholding on Ultra96-V2

FPGA-accelerated image thresholding kernel built with Vitis HLS, targeting the
Xilinx **Ultra96-V2** board. The design applies a binary threshold to an input
image on the programmable logic (PL), with a host application (using OpenCV
for image I/O) driving the kernel over the PS-PL interface.

> Note: adjust the description above if it doesn't match your exact use case —
> written from the build steps and fixes discussed during development.

## Hardware Compilation Demo

[Watch the hardware compilation walkthrough](media/image-thresholding_HW_Build-Ultra96v2.mp4)

## Platform

- **Board:** Xilinx Ultra96-V2
- **Toolchain:** Vitis HLS / Vitis Unified IDE, PetaLinux
- **Host libraries:** OpenCV (core, imgproc, imgcodecs, highgui, videoio)

## Repository Structure

```
.
├── image_thresholding-host/     # Host application source
├── image_thresholding-krnl/     # HLS kernel source (image_threshold-krnl.cpp)
├── system_project/              # Vitis system project (platform integration, build)
├── media/                       # Demo video and supporting media
├── logs/                        # Build/run logs (generated, git-ignored)
└── .gitignore
```

## Prerequisites

- Vitis / Vitis HLS (matching your PetaLinux/platform version)
- PetaLinux tools
- Git LFS (required to pull the demo video — see below)
- Ultra96-V2 platform files / BSP

## Getting the Repository

This repo uses **Git LFS** to store the demo video. Install LFS before cloning,
or run `git lfs pull` after cloning if you already have the repo:

```bash
git lfs install
git clone git@github.com:koffiah-tipoh/image-thresholding-ultra96v2.git
```

## Build Instructions

### 1. Add OpenCV to the PetaLinux Root Filesystem

```bash
cd <petalinux_project_directory>
petalinux-config -c rootfs
```

- Navigate to **`libs`** and enable:
  - `opencv`
  - `opencv-dev`
- Save, exit, then rebuild and generate the SDK:

```bash
petalinux-build
petalinux-build --sdk
```

### 2. Create/Update the Vitis Platform

```bash
mkdir vitis-platform && cd vitis-platform
```

Follow the platform creation/update steps using the PetaLinux SDK generated
above (hardware definition + PetaLinux SDK import into a Vitis platform
project).

### 3. Configure the Vitis Application Component

In the Application Component settings (gear icon in the **Flow** window),
open `UserConfig.cmake` and set:

**Compiler Settings → Directories → Include Paths (`-I`)**
```
${SYSROOT}/usr/include/opencv4
```

**Linker Settings → Libraries → Libraries (`-l`)**
```
opencv_core
opencv_imgproc
opencv_imgcodecs
opencv_highgui
opencv_videoio
```

**Linker Settings → Libraries → Library Search Path (`-L`)**
```
${SYSROOT}/usr/lib
```

> Only add libraries actually required by the `#include` directives in the
> host code. To confirm exact library names available in the sysroot:
> ```bash
> ls <vitis-platform-directory>/components/linux/sysroots/cortexa72-cortexa53-xilinx-linux/usr/lib | grep libopencv_
> ```
> Strip the `lib` prefix and `.so` extension when adding entries
> (e.g. `libopencv_core.so` → `opencv_core`).

### 4. clangd Configuration for IDE Support

Create a `.clangd` file at the project root:

```yaml
CompileFlags:
  Add:
    - -I/usr/include/c++/11
    - -I/usr/include/x86_64-linux-gnu/c++/11
```

### 5. Build the Kernel and Run Hardware Synthesis

Build the HLS kernel and system project through the Vitis Unified IDE (or
`v++`/`make` flow, depending on your project setup) to generate the `.xclbin`
for hardware.

## Issues Fixed

### AXI-Lite control ports split across two bundles (synthesis failure)

**Symptom:**
```
ERROR: [HLS 214-219] Vitis kernel mode requires that all s_axilite ports
must be bundled into one bundle. The following ports ('return' and
'input_image,output_image,n,m,threshold,maxVal') have different bundle
names: 'control' and 'control_r'.
```

**Cause:** Only the `return` port had an explicit `bundle=control` set on its
`s_axilite` pragma. All other `s_axilite` ports had no `bundle=` specified, so
HLS silently assigned them to an implicit default bundle (`control_r`),
producing two separate AXI-Lite control interfaces — which Vitis kernel mode
does not allow.

**Fix:** Explicitly set `bundle=control` on every `s_axilite` pragma,
including `return`, so all control-interface ports share a single bundle:

```cpp
#pragma HLS INTERFACE s_axilite port=input_image  bundle=control
#pragma HLS INTERFACE s_axilite port=output_image bundle=control
#pragma HLS INTERFACE s_axilite port=n            bundle=control
#pragma HLS INTERFACE s_axilite port=m            bundle=control
#pragma HLS INTERFACE s_axilite port=threshold    bundle=control
#pragma HLS INTERFACE s_axilite port=maxVal       bundle=control
#pragma HLS INTERFACE s_axilite port=return       bundle=control
```

### Missing depth specification on M_AXI ports (cosimulation warning)

**Symptom:**
```
WARNING: [HLS 214-386] A depth specification is required for MAXI interface
port 'input_image' for cosimulation.
```

**Fix:** Added a `depth=` value to each `m_axi` interface pragma so
co-simulation can correctly model the memory footprint:

```cpp
#pragma HLS INTERFACE m_axi port=input_image  offset=slave bundle=gmem0 depth=1024
#pragma HLS INTERFACE m_axi port=output_image offset=slave bundle=gmem1 depth=1024
```

> `depth` should reflect a realistic upper bound on the number of elements
> accessed (e.g. max `n*m` for the largest image the kernel will process).
> This affects simulation modeling only, not hardware behavior.

## License

Add your license of choice (e.g. MIT) and a corresponding `LICENSE` file.

## Contact

koffiah-tipoh
