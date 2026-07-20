# Adding OpenCV to a Vitis Platform via PetaLinux

This guide documents the steps to add OpenCV as a library to a Vitis platform's
PetaLinux root filesystem, and to configure a Vitis application component to
build against it.

## 1. Add OpenCV to the PetaLinux Root Filesystem

```bash
cd <petalinux_project_directory>
petalinux-config -c rootfs
```

- Navigate to **`libs`** and enable:
  - `opencv`
  - `opencv-dev`
- Save and exit the config menu.

Rebuild the project and generate the SDK:

```bash
petalinux-build
petalinux-build --sdk
```

## 2. Create/Update the Vitis Platform

```bash
mkdir vitis-platform && cd vitis-platform
```

Follow steps 1–9 described in the **Vitis Platform** project documentation to
create or update the platform using the PetaLinux SDK generated above.

## 3. Configure the Vitis Application Component

1. Select the Application Component, then open **Settings** (gear icon in the
   **Flow** window).
2. Open `UserConfig.cmake` and configure the following:

**Compiler Settings → Directories → Include Paths (`-I`) → Add Item**
```
${SYSROOT}/usr/include/opencv4
```

**Linker Settings → Libraries → Libraries (`-l`) → Add Item**
```
opencv_core
opencv_imgproc
opencv_imgcodecs
opencv_highgui
opencv_videoio
```

**Linker Settings → Libraries → Library Search Path (`-L`) → Add Item**
```
${SYSROOT}/usr/lib
```

> **Note:** The exact set of libraries to link depends on the `#include`
> directives used in the host code — only add libraries that are actually
> needed.

### Verifying available library names in the sysroot

To confirm exact OpenCV library filenames available in the platform's sysroot:

```bash
ls <vitis-platform-directory>/components/linux/sysroots/cortexa72-cortexa53-xilinx-linux/usr/lib | grep libopencv_
```

This lists all matching `.so` files. When adding entries to the Vitis linker
settings, strip the `lib` prefix and the `.so` extension
(e.g., `libopencv_core.so` → `opencv_core`).

## 4. clangd Configuration for IDE Support

Create a `.clangd` file at the root of the project with the following content:

```yaml
CompileFlags:
  Add:
    - -I/usr/include/c++/11
    - -I/usr/include/x86_64-linux-gnu/c++/11
```

This ensures the clangd language server resolves standard C++ headers
correctly for IDE features (autocomplete, diagnostics, go-to-definition).
