# Vehicle rain mixer · 1.4.20

Standalone C++17 implementation of the vehicle rain bus. It uses two banks of impact samples and one stationary drainage layer. The demo runs offline and requires no game files, sound device or third-party libraries.

## Listen and test

Run these commands from this directory with GCC or Clang.

```sh
c++ -std=c++17 -O2 demo.cpp -o rain-demo
./rain-demo
```

With Visual Studio, run the following in a Developer Command Prompt.

```bat
cl /std:c++17 /EHsc /O2 demo.cpp /Fe:rain-demo.exe
rain-demo.exe
```

The demo writes `rain-demo.wav` at the original mixer gain. It starts parked, accelerates from 4 to 7.5 seconds up to 180 km/h, passes under cover at 10.5–11.5 seconds and stops again at 13 seconds. It exits with a failure if the parked layer is absent, persists while driving or rain continues under cover after release.

## Integrate

The demo reads ordered binary chunks directly. Run `python restore.py` with Python 3.8+ to verify SHA-256 hashes and reconstruct the two raw PCM files for another host. Both files contain interleaved, stereo, little-endian signed 16-bit samples at 48 kHz.

- `rain_taps.pcm` contains 128 metal and 128 glass clips, each 1,536 stereo frames.
- `rain_runoff.pcm` contains 768,000 stereo frames of drainage. Pass `nullptr` for this bank to disable it.

Construct `rain::RainSound mixer(taps, runoff, 100)` with decoded native-endian sample arrays. Keep both arrays alive and immutable for the life of the mixer. Volume ranges from 0 to 180 percent.

Call `mixer.update(frame, roofOpen, glassOpen, approach, travel)` on each simulation tick. Increment the frame counter. Set both exposure flags false in dry conditions, on pause or under full cover. Use speeds in metres per second. For signed longitudinal speed `u` and lateral speed `v`, the vehicle model uses

```cpp
float approach = std::max(0.f,u) + .65f*std::max(0.f,-u) + .45f*std::abs(v);
float travel = std::hypot(u,v);
```

For a full 3D pose, use the larger of horizontal ground speed and absolute longitudinal speed for travel. On a single audio thread, call `mixer.mix(interleavedStereoBuffer, frameCount)` to add rain to the existing output. Use short blocks such as 480 frames. A stalled simulation update mutes the bus after about 250 ms plus a short release.

With both surfaces exposed, around 250 ms below 0.47 km/h allows drainage to fade in over 650 ms. Motion or cover releases it within 30 ms. The impact rate on glass rises with speed. Each impact decays within 32 ms.

## Audio credits

These field recordings were released under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).

- Nox_Sound, [Inside Car Roof](https://freesound.org/people/Nox_Sound/sounds/535869/) and [Inside Car Window](https://freesound.org/people/Nox_Sound/sounds/535868/). Short impacts were isolated and processed into separate banks.
- giddster, [Forest cabin summer rain 1](https://freesound.org/people/giddster/sounds/719062/). A 17-second outdoor excerpt was filtered, tapered, crossfaded and shaped in stereo to suggest water draining around a parked vehicle.
