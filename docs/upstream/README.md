# Upstream projects

OrbitInk builds on several open-source projects. I follow their development and bring in fixes or features when they make sense for my two readers, rather than merging every change automatically.

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader): reading engine and general fixes.
- [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk): drivers and hardware support.
- [CrossInk](https://github.com/uxjulia/CrossInk): reading and performance improvements.
- [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) and [BookOrbit](https://github.com/bookorbit/bookorbit): library and sync.
- [Matcha Reader](https://github.com/eszter007/matcha-reader): reading features, including series.
- [EchoPoint](https://github.com/hva-org/echopoint): possible audio and display improvements for Metalio.
- [DoceInk](https://github.com/Faga250885/Doceink): inspiration only.

The [watch registry](../orbitink-next/registre-veille.md) is where I keep track of what is worth investigating. The [initial candidate list](https://github.com/Springwip/OrbitInk/blob/0ff18b60c19b5d8dc694f5247e804cfeb3e85d1d/docs/upstream/README.md) is retained in Git history.

Before importing anything, check the exact source revision, existing functionality, dependencies, memory use, target device, tests and license. Keep the original attribution and record why the change was accepted or rejected. A repository's MIT license does not necessarily cover every dependency or the combined firmware.
