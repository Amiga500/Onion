# Button Lab v0.3.0 - Input controller test & diagnostics

A compact, self-contained **Onion** controller diagnostic app for the **Miyoo Mini, Mini Plus and Mini Flip**, with every button drawn large, or on a small Mini Plus. Written in C99 with SDL 1.2 for drawing and Linux evdev for raw button input. The native UI is 640 × 480, drawn with SDL_ttf in the system font and the accent colour chosen in Tweaks; no audio or SDL_image.

## Features

- Two views: large buttons, placed where the thumbs find them on every model, or a Mini Plus with its buttons where they are. The one chosen is kept for the next time.
- A button takes the accent colour while held and keeps a darker shade of it, with a light outline, after its first press. The last button, its presses and the count are always shown. The view with large buttons also has a bar of 15 pieces, one for each core control.
- Tracks 15 core controls: four D-pad directions, A/B/X/Y, L1/L2/R1/R2, SELECT, START and MENU.
- Optional system event indicators for VOL− and VOL+. These do not count against core completion.
- Raw `/dev/input/event0` reads without `EVIOCGRAB`; this does **not** stop or reconfigure Onion keymon. Falls back to SDL keyboard events if the device cannot be opened.
- The only file it writes is an empty one that remembers the view, `.tmp_update/config/.buttonlabDevice`.

## Controls

| Input | Action |
| --- | --- |
| Press any button | Light it up and count a press |
| Press **SELECT + START** | Exit |
| Hold **MENU** for 3 seconds | Alternative exit (for faulty SELECT or START) |
| Hold **X + Y** for 2 seconds | Reset all test results |
| Hold **L1 + R1** for 2 seconds | Change the view |
| VOL+/VOL− | Optional; only if the device generates volume key events |

The original Miyoo Mini's volume wheel is mechanical, so it does not produce separate volume button events. Onion may intercept system-level key actions. The app does not try to override those behaviors.

## Input and device compatibility

The raw input mapping follows [Onion's hardware keymap](https://github.com/OnionUI/Onion/blob/main/src/common/system/keymap_hw.h). The native renderer is designed for 640 × 480; output on higher-resolution Mini models may be scaled by the device's display software.

If no button events are detected, confirm that `/dev/input/event0` is accessible on your firmware. When fallback SDL keyboard input is used, some system buttons will not be available; the UI displays "SDL input mode" at the bottom.

**License:** MIT (`LICENSE`).
