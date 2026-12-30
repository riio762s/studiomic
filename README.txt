STUDIO MIC
A vocal plugin for the Audio-Technica AT2020. VST3, Windows 64-bit.

The plugin has to be built once on GitHub, which is free. You do not need to install anything.


1. BUILD IT
  1. Unzip this folder on your computer.
  2. Make a free account at github.com and sign in.
  3. Click + (top right) > New repository. Name it studio-mic and click Create repository.
  4. Click "uploading an existing file". Open the unzipped folder, select everything inside it
     and drag it onto the page. Wait for the files to finish, then click Commit changes.
     The list should show the folders Source and Tests, plus CMakeLists.txt.
  5. Click Add file > Create new file. In the name box type exactly:
         .github/workflows/build.yml
     Open build-workflow.txt from the unzipped folder, copy all of it, paste it into the big box,
     and click Commit changes.
  6. Open the Actions tab and click the newest run in the list. Wait for a green tick.
  7. On that run's page, scroll down to Artifacts and download Studio-Mic-Windows.

If you get a red X, click it, open the step that failed, copy the last 30 lines and paste them
into the chat where you got this.


2. PUT IT IN FL STUDIO
  1. Right-click the downloaded zip > Extract All.
  2. Copy the whole "Studio Mic.vst3" folder into
         C:\Program Files\Common Files\VST3
     Say yes if Windows asks for permission.
  3. In FL Studio: Options > Manage plugins > Find installed plugins.
  4. In the Mixer, pick the track your mic records on and add Studio Mic to an effect slot.
     If you use autotune, put autotune in the slot above it.


3. USE IT
  1. Set the gain on your audio interface so your loudest singing reaches the green zone on
     the plugin's Input meter. If the interface is right but the meter is low, turn up Input.
     This matters most: the other knobs expect that level.
  2. Leave the rest alone at first. The starting settings are the clean studio sound.
  3. Click Bypass to compare. The plugin may be louder, and louder tends to seem better, so
     match the volume with Output before you judge.

  Room      Turns down echo and noise in the gaps, once your voice has faded.
            If quiet words vanish, lower it.
  Tone      More body, less boxiness, a little clarity.
  Level     Evens out loud and quiet words. This does most of the "professional" part.
  Warmth    Gentle thickness.
  Air       Open top end. If it sounds thin or hissy, lower it.
  De-ess    Softens sharp S sounds.
  Double-click a knob to reset it.


WHAT IT CANNOT DO
  It can't remove echo while you are singing, or right as a word ends. For that, sing 4 to 6 inches from
  the mic with a pop filter, away from bare walls, with a duvet or thick blanket behind you.
  It gets you closer to an expensive mic; it is not an exact copy of one.
  Reverb and delay are not included. Add FL's own after this plugin.


LICENCE
  Free to use, including on music you sell. The plugin code is under the AGPLv3 (see LICENSE.txt),
  so if you share the plugin itself, share its source code too.
