# Motion smoothing (pictures between the world's steps)

The game's world (people, traffic, physics, Superman's moves) advances in fixed steps of 1/30 s. Above 30 frames per
second the renderer draws more pictures than there are world steps. This page explains what the game shows in those
extra pictures, the switch `SR_MOTION_SMOOTHING` (off by default) and its limits.

Every picture is fully rendered by the game. Nothing here makes pictures out of other pictures (no frame
generation).

## What the game already does

The original engine was built for this. It runs the world and the drawing on two threads with two clocks:

- The world thread (FGGameSim, 30 steps a second) writes, at the end of every step, a description of everything to
  draw (the camera, every object's position and rotation, every character's skeleton, and more) into a small ring of
  buffers, each stamped with the world time of its step.
- The drawing thread (FGGameRender, as many pictures as it can or as the frame limit allows) picks the two buffers
  around its own clock and blends them: the camera, rigid objects (cars and other props: position and rotation),
  characters (their position and every bone of the skeleton) and a few more kinds of objects, by how far its clock
  is between the two steps. 13 of the 22 kinds of objects in the buffers are blended this way.

On the Xbox 360 both ran at 30, so the blend did not matter. The port's frame-rate unlock lets the drawing thread run
faster, and the blend then works as designed. Measured on the Deck with a trace of every picture (the switch off):

- Every picture above 30 is drawn between two world steps (100 % of the pictures). The camera, the cars, the
  people's and Superman's skeletons and the cape move in every picture; a moving thing stands still in 0-3 % of the
  pictures (a stepped thing would stand still in 14-29 % of the pictures at 35-42 pictures a second).
- But the drawing clock wanders: the world time shown advances from picture to picture with a spread of 1.5-3 ms
  around the real time between the pictures, so moving things speed up and slow down slightly (6-10 % from picture to
  picture, also at the 30 limit), and the picture shows the world 57-76 ms after the newest step on average (up to
  about 90 ms). How far behind it is depends on how the clock happened to start.

## The switch

`SR_MOTION_SMOOTHING=1` (Steam: Properties -> Launch options: `SR_MOTION_SMOOTHING=1 %command%`) gives the drawing
thread a steadier clock: one world step behind the newest step that has arrived, advanced by the real time. Only the
time the drawing thread asks the buffer ring for changes; the world, its steps, the game's clocks and the sound are
untouched, and the blended values exist only in the drawing thread's copies (the game's logic never sees them).

Measured (silent test runs on the Deck, the same program with the switch off and on):

| Scene (limit) | Switch | World time per picture vs real time (sd) | Picture behind the newest step (mean / p95) | Speed jitter: camera / cars | Pictures held at the newest step |
| --- | --- | --- | --- | --- | --- |
| Title flyover (45) | off | 2.1-2.7 ms | 75 / 91 ms | 6.7-7.1 % / 7.1-7.5 % | 0 % |
| | on | 2.1 ms | 24 / 39 ms | 1.1 % / 1.6 % | 0.9 % |
| Title flyover (no limit) | off | 2.4-3.0 ms | 72-74 / 89 ms | 7.1-7.5 % / 8.1-8.6 % | 0 % |
| | on | 0.2-0.8 ms | 23-24 / 38 ms | 0.8 % / 1.0-1.9 % | 0-0.4 % |
| Street, walking (45) | off | 1.8 ms | 66 / 81 ms | 6.7 % / 6.3 % | 0 % |
| | on | 1.4 ms | 23 / 37 ms | 1.3 % / 0.9 % | 0.2 % |
| Street, walking (30) | off | 2.9 ms | 71 / 76 ms | 6.7 % / 7.1 % | 0 % |
| | on | 0.2 ms | 14 / 16 ms | 1.8 % / 0.5 % | 0 % |

"Speed jitter" = how much a moving thing's speed differs from one picture to the next (0 = perfectly even). The
frame rate (33-42 pictures a second in these scenes) and the game speed (30.0 world steps a second, game time = real
time) are the same in both modes. At the 30 limit every picture lands at the same place between two steps (one new
world state per picture, as before, now evenly spaced).

- The cost is 1-2 microseconds of CPU per picture (the clock and a look at the buffer ring); the frame rate is the
  same: 18 interleaved runs in the street at 30, 45 and without a limit, the program before and the new one with the
  switch off and on, all within the run-to-run spread (30.0, 33-36, 32-35 FPS).
- With the switch off the program does exactly what it did before (the game's own clock).

## Limits

- The picture trails the newest world step by 14-24 ms on average (16-39 ms at the 95th percentile), less than one
  step. With the switch off it trails by about two steps (57-76 ms).
- When a world step itself comes late (a hitch of the world thread, for example while the city streams in), the
  picture holds at the newest step until the next one arrives (0-0.9 % of the pictures in the scenes above). With
  the switch off the larger delay hides hitches up to about 30 ms.
- What the game does not blend (9 of the 22 kinds of objects in the buffers, not identified yet) moves in steps of
  1/30 s either way.
- The frame rate itself does not change: the game's render thread needs about 27 ms per picture in the street, so
  real pictures stay around 33-42 per second. A steady 45 (two refreshes of the Deck's 90 Hz screen each) needs that
  time below 22 ms.
- Not in the in-game menu yet; no player test yet.

## Diagnostics

`SR_MOTION_TRACE=<file>` writes one line per picture and per world step: the clock the game would use and the one
used, the two steps blended and the fraction, the newest step, and the positions of the camera, the cape, the
vehicles and the skinned characters (their root and two bones) as the drawing thread sees them. The format is
described at the top of `port/src/motion_smoothing.cpp`.

## How it works (for developers)

- World step: `821494C0` opens a stream of the render state buffer (`82787650`, time = the world scheduler's
  `+80`), the step's systems write their render packets, `82787730` publishes it.
- Picture: `821491A0` passes the render scheduler's clock (`+80`) to `82787520`, which locks the newest published
  stream at or before that time and the oldest after it and stores the fraction; the packet readers (`827877A8`)
  read the older stream and blend the newer one in. Without a newer stream the clock is set back to the newest step.
- The camera blend is `8277A048` (two 96-byte view blocks, only when their view flags match), rigid objects
  `822E9160` (rotation quaternion and position), skinned characters `822E9420` (the root and every bone).
- The switch hooks `82787520` (the time) and `82787730` (the wall-clock time of each publication) and computes
  `time = now - latency - 4 ms - step` (`port/src/motion_smoothing_policy.h`): the latency is the third largest of
  the last 30 publications' (wall clock - world time), so one late step does not hold the following second back, and
  the step is the time between the two newest publications; the result never goes backwards and never passes the
  newest step.
