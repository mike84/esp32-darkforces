# Source credits and terms

This repository contains hardware integration and build tooling. Upstream code is retrieved locally during preparation. The revisions below identify the source used by the build. Each upstream project retains its own terms and notices. No rights to third-party game data or trademarks are granted here.

- [recrof/Duke3D-ESP32S3 at 9053c219c1](https://github.com/recrof/Duke3D-ESP32S3/tree/9053c219c1dd87898fa5988ebbb68c951fbbe9fa) — recrof's Duke3D-ESP32S3, based on Nicola Wrachien's MGM240 work and Chocolate Duke3D. The panel, font, codec initialization, engine and data converter come from this tree as required by each build. See LICENSE and individual source headers, including the Build engine terms.
- [esp-cpp/TheForceEngine at 6e9a038fd7](https://github.com/esp-cpp/TheForceEngine/tree/6e9a038fd75bf57db43af6df28632a663d39f031) — esp-cpp's ESP32 adaptation of The Force Engine, based on BSzili's Amiga port. See README.md and VENDOR.md for its GPLv2 notice and provenance.
- [esp-cpp/esp-box-emu at 7353f2dff9](https://github.com/esp-cpp/esp-box-emu/tree/7353f2dff9416347e4fc022ad5b7f4bbc71bd66d) — esp-cpp's esp-box-emu supplies the pool allocator and gamepad declarations. Its MIT notice is in LICENSE.

See also [ESP32 arcade board support](https://github.com/mike84/esp32-arcade-platform). The exact board support commit is recorded in prepare.py.

Keep generated projects, firmware, archives, converted data and saves local. Review the applicable source and distribution terms before sharing any derived build.
