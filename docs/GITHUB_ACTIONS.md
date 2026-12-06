# ReccaNX GitHub Actions build

The Nintendo Switch NRO workflow runs manually from **Actions → Nintendo Switch NRO → Run workflow**, and automatically for version tags (v*).

## ROM input (required)

The ROM is deliberately not stored in this repository or included in build artifacts. Before running the workflow:

1. Host your own clean Japanese Recca ROM at a direct HTTPS download URL.
2. In **Settings → Secrets and variables → Actions**, create a repository secret named RECCA_ROM_URL containing that URL.
3. Run the workflow.

The workflow downloads the ROM into the runner's temporary directory, checks for an iNES header, builds the native NESRecomp generator and Switch target inside devkitPro's devkitpro/devkita64 container, and uploads only ReccaNX.nro plus its SHA-256 file. The ROM is not uploaded as an artifact or attached to a release.

## Install

Copy ReccaNX.nro to:

    sdmc:/switch/ReccaNX/ReccaNX.nro

Copy the same ROM used for the build to:

    sdmc:/switch/ReccaNX/recca.nes

The runtime expects that path. A successful CI build verifies compilation and packaging only; actual graphics, audio, controls, and runtime behaviour still require testing on a Switch.
