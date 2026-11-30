# Experiment workspace: basic usability

Particle opens **Uniform gravity / free fall**, paused at time zero.
Click a library row to open that experiment directly, including while another run
is playing. Unapplied parameter edits present Apply & open, Discard & open and
Cancel switch; the loaded scene stays selected until switching succeeds.

The source-built viewer includes built-in experiments. The released desktop app
includes the full library described below.

In the desktop app, the **Demos** library contains all five basic presets, three-sphere arrival,
and qualified arrival, bounce and rolling examples. **Tests** contains all 64
numerical fixtures; **Templates** contains the five editable configurations;
**Recordings** opens four complete bundled runs by name. **All** and **Refusals**
retain explicit access. Search applies inside the selected category.

- **Exact clock:** elapsed physical time, accepted steps and progress, without a
  misleading particle-selection prompt.
- **Uniform gravity / free fall:** one sphere under constant gravity, no floor.
  A fixed metre ruler and accepted-position trace show its fall. The sphere exits
  the escape bounds before the five-second clock finishes; the view explains this.
- **Floor collector:** the initial camera includes the sphere and collecting floor.
  Height, velocity and deposited status explain the outcome.
- **Analytical airflow collector:** the same fixed context plus prescribed flow
  velocity. Drag is weak with these parameters; compare flow and particle velocity
  in State. No mutual fluid feedback is implied.
- **Contact: rolling spheres:** the short slide-to-roll transition has a labelled
  0–10 mm displacement instrument. Physical travel and spin are small; the
  instrument magnifies the readout, not the physical body radius.

**Watch** pacing gives short experiments at least four seconds of presentation;
its multiplier is displayed. The 1/8x, 1x and 4x choices remain. Pacing changes wall
time only: physical steps and accepted states remain exact. Play pauses/resumes;
Step advances one accepted step. Space toggles playback, F restores experiment
framing, and the arrow keys inspect retained states. Drag orbits, Shift-drag pans,
and the wheel zooms. Follow motion is optional and starts off.

The stable camera includes meaningful context. The green grid is an actual
collision plane; rulers and traces are annotations. Small rings are selection
markers, and the physical-radius glyph is preserved. The yellow arrow indicates
velocity direction; its length is normalized, not a velocity scale. Click a sphere
to inspect it. State and Details can scroll.

For live runs of at most 4096 steps and eight bodies, Play or Step from time zero
automatically starts bounded accepted-state capture. When paused, the timeline can
seek the captured interval without advancing the live owner. A new capture
replaces the preceding in-memory recording; save it first to retain it. Return to
live is available in Record. Longer runs use bounded live history; a full run
exceeds the existing 4097-state budget. Explicit capture can retain a prefix, and
reports its status. No silent decimation or invented interpolation is used.

Open reference starts at its earliest retained sample. The notice, viewport and
timeline identify partial reference histories and their actual physical range.
A stored quiet tail does not contain earlier contact events. Use the initial state
for a live run or a complete named recording where supplied.

File/Open and save controls use native file choosers. Record/Open and Save choose
`.psr` files separately from solver scenarios/checkpoints/results. Saving remains
create-only; selecting an existing file does not overwrite it. Closing/replacing
the app does not automatically save parameter edits or an in-memory recording.
