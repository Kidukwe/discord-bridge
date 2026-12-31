# Discord Bridge

**Stream your DAW audio and microphone to Discord while monitoring through your ASIO audio interface.**

Discord Bridge is a free and open-source 64-bit Windows VST3 effect designed for FL Studio and audio interfaces such as the Focusrite Scarlett Solo. It sends a mixed copy of the project and microphone to VB-CABLE, leaving the stereo master signal untouched.

![Discord Bridge interface](docs/plugin-ui.png)

## Download

[Windows x64 releases](https://github.com/Kidukwe/discord-bridge/releases) · [Инструкция на русском](START_HERE.html)

Windows 11 x64, a VST3-compatible DAW with sidechain support, and [VB-CABLE](https://vb-audio.com/Cable/) are required.

## Quick start

1. Install VB-CABLE and restart Windows if required. Extract the Windows release and run `Install.cmd` as administrator with FL Studio closed.
2. In FL Studio, rescan plugins and add Discord Bridge to the Master after your effects. Keep your interface's ASIO driver selected.
3. Assign your physical microphone to a separate mixer track. Route it to the Master as a **sidechain only**, then map the plugin's Mic sidechain input in the FL Studio wrapper. Enable input monitoring on the microphone track and disable Smart Disable for the plugin.
4. Select `Auto | VB-CABLE` or the desired cable input and enable **Send to Discord**. Adjust Music and Mic levels independently.
5. In Discord, select **CABLE Output** as the input and your interface as the output. Use headphones and turn off noise suppression, echo cancellation, and automatic gain control if they interfere with music. Disable the screen share's audio to avoid duplicate transmission.

```mermaid
flowchart LR
    A[DAW project] --> B[Discord Bridge]
    M[Microphone via ASIO] -->|Sidechain| B
    B -->|Unchanged stereo| H[Audio interface / headphones]
    B -->|Mixed copy via WASAPI| C[VB-CABLE]
    C --> D[Discord voice input]
```

## Features

- Bit-identical stereo master pass-through with zero reported plugin latency.
- Separate music and microphone gain with signal meters and peak protection.
- Automatic cable discovery, manual endpoint selection and asynchronous reconnection.
- Project-persistent device and gain settings. Transmission requires explicit activation after reopening.
- Bounded lock-free audio FIFO and sample-rate conversion for the independent endpoint clock.

## Build and verification

See [build instructions](BUILD.md) and [test report](TEST_REPORT.md). The published Windows build was cross-compiled on macOS and passed Windows x64 tests under Wine, including native VST3 factory loading and audio processing. A user subsequently reported that the plugin works on their friend's setup. Hardware, DAW, and Discord configurations can differ, so use the checklist in the setup guide.

The Discord voice channel may compress the mixed audio and limit stereo quality.

## License

[GPL-3.0-only](LICENSE). See [third-party notices](THIRD_PARTY.md) for JUCE, the VST3 SDK, miniaudio and the cross-compilation runtime. Discord Bridge is an independent community project.
