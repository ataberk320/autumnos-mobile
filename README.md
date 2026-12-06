Repairing missing and spaghetti codes.<br>
<br>

**Disclaimer:** Some parts may be AI-Generated (minimally)<br>
**Disclaimer 2:** This project is currently on testing process, there can be some AI patches and bugs!


<br>
**AI usually used for tidying codes and debugging.*

<img width="148" height="148" alt="1000005253-removebg-preview" src="https://github.com/user-attachments/assets/cfffca9c-ce59-412f-b2d0-dea410e5b420" />
 
# **The AutumnOS Project**

Repairing missing components, refactoring spaghetti code, and improving system reliability.

«Development Disclaimer: AutumnOS is currently under active development and testing. Some components may contain bugs, incomplete implementations, or experimental patches.

AI Assistance: AI tools are used minimally, mainly for code cleanup, refactoring, debugging, and troubleshooting.»

---

Overview

AutumnOS is a Linux-based operating system project targeting the following architectures:

- RV64 (RISC-V)
- x86_64
- AArch64

The project aims to provide a common userspace and hardware abstraction layer across supported architectures, while allowing device-specific hardware implementations.

Interesting Features

- Dual Audio Subsystem: An audio subsystem supporting OSS and ALSA.
- ChatTunnel: A shared-memory-based IPC communication mechanism.
- AutixSurf: A layer management system for the windowing environment.
- Tabloader: A kernel driver designed to expose HAL and API tables through globally accessible addresses.
- Symbol Loader: Loads and prepares HAL and API libraries before SysUI initialization.
- Whike: AutumnOS's own C utility library, providing mathematical and time-related functions.
- Sooraavali: AutumnOS user interface built with Qt 6.

Component Development Status

Component| Status
DRM| Hardware Tested
AutixSurf| Under Testing
ChatTunnel| Implemented
Tabloader| Hardware Tested
Symbol Loader| Hardware Tested
V4L2| Implemented
Coder| Cancelled
HAL| Partial
Audio System| QEMU Tested

Testing terminology:

- Implemented: Implementation exists but may not have been fully tested.
- Partial: Some functionality is available.
- QEMU Tested: Tested in a virtual machine.
- Hardware Tested: Tested on physical hardware.
- Under Testing: Currently being developed and tested.
- Cancelled: Development discontinued.

Hardware Compatibility

AutumnOS targets multiple architectures and hardware platforms.

Hardware-dependent features are handled through device-specific HAL implementations.

A feature working on one device does not necessarily guarantee compatibility with another device.

Linux Kernel

AutumnOS currently uses a Linux 6.1-based kernel.

To download the original Linux 6.1 release candidate source:

wget https://cdn.kernel.org/pub/linux/kernel/v6.x/testing/linux-6.1-rc3.tar.xz
tar -xf linux-6.1-rc3.tar.xz
cd linux-6.1-rc3

Licensing

AutumnOS original components, Sooraavali User Interface, and theme icons are licensed under GPL-3.0.

The Linux kernel and kernel-derived components retain their respective original licenses. Individual source files may have different licensing terms.

Third-Party Software & Licenses

Component| License
Qt 6.8.5| LGPL-3.0 / GPL-3.0 (module-dependent)
libdrm| MIT
tinyalsa| BSD-3-Clause
U-Boot| GPL-2.0-or-later
libpng| libpng License
libjpeg| Implementation-dependent
giflib| MIT (verify version)
minimp3| CC0-1.0 (verify version)
minimp4| CC0-1.0 (verify version)
FreeType| FTL / GPL-2.0-or-later
Wayland| MIT
OpenSSL 1.1.1| OpenSSL License / SSLeay License
HarfBuzz| MIT (verify version)

Third-party components retain their original licenses and copyright notices. Actual licensing terms depend on the versions and build configurations used.

Development Notes

AutumnOS is still experimental. Features, drivers, and hardware compatibility may change during development.

Contributions, bug reports, and testing feedback are welcome.

---

The AutumnOS Project — Building a flexible Linux-based operating system.