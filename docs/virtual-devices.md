# Virtual microphone and camera

Video conferencing apps (Zoom, Meet, Teams) share screens at a low frame rate
and don't send the sound of a video you play. `present` works around both:

- **Virtual microphone:** the **Audio Mixer** dock mixes your microphone with
  the sound of the slide's video and plays the mix into a virtual audio device.
  The meeting app uses that device's other end as its microphone.
- **Virtual camera** *(in progress)*: the slide's video is sent to a virtual
  camera at full frame rate, which the meeting app uses as its camera.

Wear headphones. If the video plays through speakers, your real microphone
picks it up and the meeting hears it twice.

## Virtual microphone

Each OS needs a virtual audio device: a pair of ends where whatever is played
into one end can be recorded from the other.

### Windows: VB-Audio Virtual Cable

1. Download the driver pack from <https://vb-audio.com/Cable/> (free;
   donationware), unzip it, right-click `VBCABLE_Setup_x64.exe` and choose
   **Run as administrator**, then click **Install Driver**. For a silent
   install from an elevated prompt: `VBCABLE_Setup_x64.exe -i -h`.
2. Check that Windows still uses your real speakers and microphone as the
   defaults (**Settings → System → Sound**). The installer can change them.
3. In `present`'s **Audio Mixer** dock, set **Output** to
   **CABLE Input (VB-Audio Virtual Cable)**, pick your microphone, and tick
   **Send mix to output**.
4. In the meeting app, choose **CABLE Output (VB-Audio Virtual Cable)** as
   the microphone.

Use **CABLE Input**, not **CABLE In 16ch**: the 16-channel endpoint is meant
for multichannel apps.

### Linux: PipeWire / PulseAudio null sink

```sh
pactl load-module module-null-sink sink_name=present_mic \
    sink_properties=device.description=present_mic
pactl load-module module-remap-source master=present_mic.monitor \
    source_name=present_mic_in source_properties=device.description=present-mic
```

In `present`, set **Output** to **present_mic**. In the meeting app, choose
**present-mic** as the microphone. The second command is needed because
Chrome hides "Monitor of …" sources. The devices last until you log out. To
make them permanent, put the two `load-module` lines (without `pactl`) in
`~/.config/pulse/default.pa`, or add an equivalent PipeWire config.

### macOS: BlackHole

Install [BlackHole](https://existential.audio/blackhole/) 2ch
(`brew install blackhole-2ch`). In `present`, set **Output** to
**BlackHole 2ch**. In the meeting app, choose **BlackHole 2ch** as the
microphone. BlackHole is GPL, so `present` doesn't bundle it.

## Virtual camera

### Linux

Use `v4l2loopback`. Sending to it from `present` isn't written yet.

### Windows

`present` will register its own camera through Windows'
`MFCreateVirtualCamera` (Windows 11). Until then, OBS Studio works: in OBS,
add a **Window Capture** of `present`'s slide-show window, click
**Start Virtual Camera**, and choose **OBS Virtual Camera** in the meeting app.

### macOS

Not started. It needs a CoreMediaIO camera extension, which must be signed.
