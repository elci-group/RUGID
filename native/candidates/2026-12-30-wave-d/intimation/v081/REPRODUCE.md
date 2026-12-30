Use the exact expanded 0.4→0.7 chain and pinned source bank. Overlay this archive in a separate test working directory; 0.8 does not change native renderer headers. Verify SHA256SUMS-08. Existing bank and TEEF_TEXMAT settings remain required.
- sh build08.sh sensory-check; ./sensory-check. Add -O1 -fsanitize=undefined -fno-sanitize-recover=all to reproduce UBSan scenario check. Report compares full, absent, stale, ablated, expected and noise inputs.
- sh build08.sh native-sensor-check; ./native-sensor-check 0; ./native-sensor-check 1; ./native-sensor-check 2: actual native source joint/skin/contact audits, all 3 LODs. SensorWalker selects fusion; prior GroundWalker remains available.
- sh build08.sh sensory-guard; ./sensory-guard: exact duplicate named packet evolution and transactional invalid input.
- g++ -std=c++17 -O2 controller-check.cpp -o controller-check; ./controller-check: old controller. g++ -std=c++17 -O2 -pthread probe.cpp -o probe; ./probe trace.csv: previous headless. sh build08.sh knee-check; ./knee-check 0: 0.7 base. sh build08.sh legacy-check; ./legacy-check raw | sha256sum: previous raster/depth.
- sh build08.sh capture08; ./capture08: FFmpeg libx264/drawtext/default host font. Silent. No raw third-party video, individual mocap or force data included.
Parent functional catalogue exact SHA and stable IDs in channel-binding.json. Packet implementation native-sensory.hpp.

0.8.1 changes stable packet labels only. See SIDE-BINDING-08-1.md and side-check.cpp.
