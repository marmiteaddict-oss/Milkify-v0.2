# Milkify v2 (VST3)

One milk level (0-100 %, shown as Fat %) drives the effects together. The flavour changes what they are.

All flavours: soft saturation (2x oversampled) plus a slow chorus and slight phaser (above ~250 Hz, so the low end stays solid).

- Regular: high-shelf cut, starting above 12 kHz and sliding down to 1 kHz, reaching -10 dB at 100 %
- Chocolate: as Regular, plus much stronger saturation, a very slight bit-crush and a subtle ~0.5 s room reverb
- Strawberry: the shelf becomes a LOW shelf, 30 Hz up to 8 kHz, reaching -10 dB at 100 %

Gain knob: 0 to +5 dB make-up gain (drag up/down, double-click to reset).
At 0 % milk the audio passes through unchanged, delayed by the reported latency (49 samples at 48 kHz).
Milk level, gain and flavour are all saved with the Cubase project and can be automated.

The droplet (top right) opens the About window. The PayPal button and QR code in it are links.

## Build online (GitHub)
1. Upload everything in this folder (including the hidden .github folder) to a new GitHub repository.
2. Open the Actions tab. The build starts by itself (about 5-15 minutes).
3. When it shows a green tick, open it and download "Milkify-VST3-Windows".
4. Unzip it and copy the "Milkify.vst3" folder into C:\Program Files\Common Files\VST3
5. In Cubase: Studio > VST Plug-in Manager > rescan.

## Build at home
Install Visual Studio 2022 Community ("Desktop development with C++") and Git, then in a
Developer PowerShell window in this folder:

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

The plugin appears in: build\Milkify_artefacts\Release\VST3\Milkify.vst3
