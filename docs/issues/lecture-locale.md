# Bundle Sendspin for local playback on Linux

This is a packaging proposal. See the [Music Assistant setup in the README](../../README.md#play-on-this-pc) for current installation instructions.

## Problem

Sillage starts **Ce PC** automatically. CMake can install sendspin-cli 1.0.1 alongside Sillage with `SILLAGE_SENDSPIN_CLI`. Linux packages still need to supply this binary, its notices and its shared library dependencies, or depend on an appropriate package.

## Goal

After installing Sillage and connecting to a compatible Music Assistant server, a user can play a track on the computer without manually installing or configuring Sendspin.

## Acceptance criteria

- [ ] Each distributed Linux package supplies Sendspin and its audio dependencies or installs them automatically.
- [ ] The desktop launcher works without the development environment or manual PATH changes.
- [ ] **Ce PC** is selected by default even if a browser or other output is available. The app remembers an explicitly selected remote output.
- [ ] The first track requested during startup plays when the output is ready.
- [ ] When setup fails, Sillage reports the cause and offers a retry or the choice of another output.
- [ ] A clean installation test confirms nonzero PCM on a dedicated virtual output and verifies that the audio process stops on exit.
- [ ] Documentation covers installation and server requirements.
