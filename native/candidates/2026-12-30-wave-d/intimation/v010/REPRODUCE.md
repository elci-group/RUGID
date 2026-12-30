Use the exact preceding expanded 0.4→0.9 native candidate chain and pinned renderer/source-bank assets. Overlay in a new isolated test directory, not title checkout.
1. sha256sum -c renderer-inputs-010.sha256; patch --fuzz=0 -p1 <renderer-v09-v010.patch; sha256sum -c renderer-outputs-010.sha256.
2. Use pinned RUGID_MERGED, RUGID_BASE, original TEEF_HUMAN_BANK, TEEF_TEXMAT_BANK and TEEF_TEXMAT=1.
3. sh build010.sh native-compare; ./native-compare reproduces full matched audit with independent actual native segment-point COM aggregate and matched-trace.csv. Filter derivative is identical on both arms. Same-distance time crossing at 2 m within original straight interval.
4. sh build010.sh native-balance-check; ./native-balance-check 0; ./native-balance-check 1; ./native-balance-check 2 covers all actual source rigs/LOD/terrain/payload fixtures. sh build010.sh balance-guard; ./balance-guard deterministic invalid-input and physical projection guards.
5. sh build010.sh turn-probe; ./turn-probe old 0.9 opt-out. sh build010.sh legacy-check; ./legacy-check raw | sha256sum old native colour/depth. g++ -std=c++17 -O2 -pthread probe.cpp -o probe; ./probe trace.csv old headless trajectory.
6. sh build010.sh capture010; ./capture010 generates actual 12s silent native A/B video with prior/new speed trace. FFmpeg x264/drawtext/default font required. Source footage not included.
BalanceWalker native entrypoint takes optional parcel mass and balance-enable flag; a false balance flag with zero parcel retains prior ordinary locomotor behavior. Model values are explicitly illustrative.
