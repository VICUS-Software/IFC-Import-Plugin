# SIM-VICUS IFC-IMPORT PLUGIN

[![Ubuntu 24.04](https://github.com/VICUS-Software/IFC-Import-Plugin/actions/workflows/IFCImportPlugin-Ubuntu2404.yml/badge.svg)](https://github.com/VICUS-Software/IFC-Import-Plugin/actions/workflows/IFCImportPlugin-Ubuntu2404.yml)
[![Windows VC2022](https://github.com/VICUS-Software/IFC-Import-Plugin/actions/workflows/IFCImportPlugin-WindowsVC2022.yml/badge.svg)](https://github.com/VICUS-Software/IFC-Import-Plugin/actions/workflows/IFCImportPlugin-WindowsVC2022.yml)
[![IFC Conversion Tests](https://github.com/VICUS-Software/IFC-Import-Plugin/actions/workflows/IFCConversionTests.yml/badge.svg)](https://github.com/VICUS-Software/IFC-Import-Plugin/actions/workflows/IFCConversionTests.yml)

IFC to building energy simulation (BES) support and conversion library, written in C++.

Uses https://github.com/ifcquery/ifcplusplus to read IFC files. Then converts/extracts and provides data needed for Building Energy Performance Simulation tools in a convenient high-level interfaces.

Version 1.1, requires SIM-VICUS >= 1.5.

## Prerequisites

- CMake >= 2.8
- Qt6 (Core, Gui, Widgets, Xml, Svg, PrintSupport, Network, Concurrent)
- C++17 compiler

## Building

### 1. Clone repository and initialize submodules

```bash
git clone --recursive <repo-url>
```

Check that the SIM-VICUS submodule is on the master branch. Sometimes the head points to a wrong commit.

### 2. Create symlinks to SIM-VICUS libraries

```bash
cd externals
./_createLinuxSymlinks.sh     # Linux
# createWindowsSoftlinks.bat  # Windows (requires admin privileges)
```

This creates symlinks to needed libraries (IBK, IBKMK, TiCPP, QtExt, etc.) from the SIM-VICUS submodule. Check afterwards that all symlinks are valid. If empty folders are created, rerun the script.

### 3. Build with CMake

**Linux/macOS:**

```bash
cd build/cmake
./build.sh [cores] [debug|release|reldeb] [verbose]
# Example:
./build.sh 8 release
```

**Windows (Visual Studio 2022):**

```bat
cd build\cmake
build_VC_x64.bat
```

### Build output

| Platform | Executable | Plugin |
|----------|-----------|--------|
| Linux | `bin/release/IFC2BESTest` | `bin/release/libImportIFCPlugin.so` |
| Windows | `bin/release_x64/IFC2BESTest.exe` | `bin/release_x64/ifcplusplus.dll` |

### 4. Deploy plugin

Copy `libImportIFCPlugin.so` (or `.dll`) to the SIM-VICUS plugin folder.

## Conversion test suite

The workflow [IFC Conversion Tests](.github/workflows/IFCConversionTests.yml) builds the plugin and converts every IFC
file in [`data/conversion-tests`](data/conversion-tests) with the `IFC2BESTest` CLI on each push and pull request.
Each file is converted twice, with the settings of the two main scenarios of the SIM-VICUS import dialog:

| Mode | Import dialog scenario |
|------|------------------------|
| `matching` | standard approach and dialog default (medium matching): space boundaries are created by matching the space geometry with the building elements |
| `spaceboundaries` | "use space boundaries": the IfcRelSpaceBoundary geometry from the IFC file is used |

The key numbers of the import summary are compared with [`baseline.json`](data/conversion-tests/baseline.json).
A run fails if a conversion crashes, times out or does not complete, or if a result gets worse than the baseline:
fewer rooms or valid rooms (closed room shell), more rooms with errors or more windows/doors without a room.
The result table, logs and `.vicus` summaries are attached to each workflow run.

Current baseline (rewritten by `--update-baseline`):

<!-- conversion-test-table:start -->
| File | Mode | Rooms | Valid | Error | Openings without room |
|---|---|---|---|---|---|
| AC20-FZK-Haus.ifc | matching | 7 | 7 | 0 | 0 |
| AC20-FZK-Haus.ifc | spaceboundaries | 7 | 6 | 0 | 0 |
| FamilyHouse_AC13.ifc | matching | 19 | 19 | 0 | 0 |
| FamilyHouse_AC13.ifc | spaceboundaries | 19 | 19 | 0 | 0 |
| Office building.ifc | matching | 3 | 3 | 0 | 0 |
| Office building.ifc | spaceboundaries | 3 | 3 | 0 | 0 |
| SmallOffice_d_IFC2x3.ifc | matching | 29 | 29 | 0 | 1 |
| SmallOffice_d_IFC2x3.ifc | spaceboundaries | 29 | 28 | 0 | 0 |
<!-- conversion-test-table:end -->

Run the tests locally after a build:

```bash
export LD_LIBRARY_PATH=$PWD/externals/HiGHS/lib_x64:$LD_LIBRARY_PATH
python3 scripts/conversion_test.py --bin bin/release/IFC2BESTest --out /tmp/conversion-test
```

If a change improves the results, update the baseline and the table above and commit both:

```bash
python3 scripts/conversion_test.py --bin bin/release/IFC2BESTest --out /tmp/conversion-test --update-baseline
```

Only freely available sample models may be added to `data/conversion-tests`, as this repository is public.
