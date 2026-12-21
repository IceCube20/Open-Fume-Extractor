# P4 Audio and Custom Sounds

[Handbook](README.md) | [Deutsch](../de/audio.md)

Applies to the [current firmware matrix](versions.md).
## Setup
Supported Waveshare P4 MCUs provide ES8311/I2S speaker output; MCU-S3 does not. Connect a speaker only as specified by the carrier, never as a direct GPIO load.
In Network/System enable audio, set volume and choose separate sounds for startup, warning, error and critical error. Test Preview, then Apply audio. Defaults are audio off and 20% volume.
Missing main selections are warnings. Required main-output faults have critical audio priority; other module errors use the regular error tone. Visual alarm color alone does not distinguish these two audio priorities.
New fault bits and escalation trigger sounds, not every status poll. Critical tones may be once or every 15/30/60/120 seconds according to settings and can preempt the startup melody.
## Custom Clips
Four fixed slots are available. Choose a browser or P4 USB/SD file, import, preview and assign it to an event. USB/SD need not remain attached after storage.
Input is at most 2 MiB and 10 seconds. Prefer WAV/MP3; OGG/M4A/AAC/FLAC depend on browser decoders. Conversion runs locally to mono PCM WAV, 16-bit, 16 kHz. The MCU separately validates canonical WAV; an arbitrary WAV variant is not necessarily suitable directly.
Each slot allows at most 320044 bytes. A playing slot cannot be replaced/deleted concurrently. Automatic events fall back to their built-in tone if a clip is missing/busy; Preview may report an error.
## Persistence and Backup
Clips reside in LittleFS and survive ordinary OTA/reboot. Full erase or filesystem formatting removes them. JSON configuration backups contain assignments, not the clips: keep originals separately.
A failed import should preserve the existing file. After an interrupted upload, inspect the state after reconnecting instead of repeatedly restarting blindly.
## Sound Editor
The [OFE Sound Editor](https://icecube20.github.io/Open-Fume-Extractor/tools/sound-editor/) creates compatible clips in the browser; a portable [ZIP](../../tools/OFE-Sound-Editor.zip) is available. The Gong is synthesized original audio, not an original vehicle recording.
Sound is additional feedback, not a substitute for dependable alarm display or safety-rated shutdown.
