// Full names, explanations and examples for the command list. Every text describes what engine.cpp does with the value.
#include "defs.h"
struct Info { const char *name, *text, *ex; };
#define LEVEL "00 is silent, FF is the loudest."
#define AMOUNT "00 is none, FF is the most."
static const Info SEQ[F_COUNT] = {
  {"Arpeggio", "Jumps quickly between the note and two higher ones, so one track sounds like a chord. The digits are the two extra notes, counted in keys.", "ARP47 = major chord, ARP37 = minor chord"},
  {"Chance", "Makes things play only sometimes. First digit: everything to the left of it. Second digit: the commands to the right. 0 is never, F is always.", "CHA8F = the note plays about half the time"},
  {"Delay", "Starts this row later, by a number of ticks. A step is normally 6 ticks long.", "DEL03 = half a step late"},
  {"Groove", "Switches this track to another groove, which sets how long each step lasts. Good for swing.", "GRV01 = use groove 01"},
  {"Hop", "Skips the rest of this phrase, including this row, and goes to the next phrase at the row in the second digit. FF stops the track.", "HOP00 = next phrase from the top"},
  {"Kill", "Cuts the note off hard after a number of ticks. A step is normally 6 ticks.", "KIL03 = cut after half a step"},
  {"Randomize", "Changes the last command in this column by a random amount. The digits are the most that can be added to each of its digits.", "RND0F = add a random 0 to F"},
  {"Randomize left", "Adds a random amount to the command on its left. In column FX1 it changes the instrument (first digit) and the note (second digit).", "RNL0C in FX1 = up to 12 keys higher"},
  {"Retrigger", "Plays the note again and again, like a drum roll. Second digit: ticks between hits. First digit: 1-7 gets quieter, 8-F gets louder.", "RET03 = a hit every 3 ticks"},
  {"Repeat", "Repeats the last command in this column on every row that follows, adding this value each time. Makes ramps. 00 stops it.", "REP10 = add 10 on every row"},
  {"Remix", "Makes tracks on the left jump to another row of their phrase. First digit: how many tracks. Second digit: the row.", "RMX20 = 2 tracks jump to row 0"},
  {"Every Nth time", "Plays only on some passes of this phrase. First digit: things to the left. Second digit: commands to the right. 1 is every 2nd pass, 3 every 4th.", "NTH10 = the note plays every 2nd pass"},
  {"Pitch slide", "Glides from the previous note to this one instead of jumping. The value is how long that takes, in ticks.", "PSL06 = glide for one step"},
  {"Pitch bend", "Bends the note further and further while it plays. 01-7F goes up, 80-FF goes down. The closer to 00, the slower.", "PBN10 = bend up, PBNF0 = bend down"},
  {"Vibrato", "Wobbles the pitch gently. First digit: speed. Second digit: depth.", "PVB46 = soft vibrato, PVB00 = off"},
  {"Extreme vibrato", "The same as vibrato, but much faster and deeper. Good for sirens and noises. First digit: speed. Second digit: depth.", "PVX48 = wild wobble, PVX00 = off"},
  {"Track scale", "Keeps the notes of this track inside a scale. First digit: key, 0 is C and B is B. Second digit: number of the scale.", "SCA91 = key of A, scale 01"},
  {"Global scale", "Keeps the notes of all tracks inside a scale. First digit: key, 0 is C and B is B. Second digit: number of the scale.", "SCG01 = key of C, scale 01"},
  {"Random seed", "Restarts the dice used by chance and randomize on this track. The same value always gives the same random pattern.", "SED01 at the top of a phrase = repeats alike"},
  {"Song hop", "Jumps this track to another row of the song. 01-7F goes down, 80-FF goes back up. Only works while the song plays.", "SNG01 = next row, SNGFF = one row back"},
  {"Table", "Starts a table on this track: a small list of changes that runs along with the note.", "TBL20 = run table 20"},
  {"Table hop", "Makes the running table jump to a row, given by the second digit.", "THO08 = jump to row 8"},
  {"Table speed", "Sets how many ticks each row of the table lasts. FF runs it as fast as possible, 200 rows a second.", "TIC06 = one table row per step"},
  {"Second table", "Runs another table next to the one the instrument already uses. 00 stops it.", "TBX80 = also run table 80"},
  {"Tempo", "Sets the speed of the song. The value is the BPM written in hex.", "TPO78 = 120 BPM, TPO8C = 140 BPM"},
  {"Transpose song", "Moves the notes of the whole song up or down. 01-7F is up, 80-FF is down, one key per number.", "TSP02 = 2 keys up, TSPFE = 2 keys down"},
  {"Note off", "Lets go of the note after a number of ticks, so it fades out the way the instrument does. Softer than Kill.", "OFF06 = let go after one step"},
  {"Mix volume", "Volume of the whole song. " LEVEL, "VMV80 = about half"}, {"ModFX depth", "How strongly the chorus, phaser or flanger moves. " AMOUNT, "XMM40 = gentle"}, {"ModFX speed", "How fast the chorus, phaser or flanger moves.", "XMF20 = slow, XMFC0 = fast"},
  {"ModFX stereo width", "How wide the modulation effect sounds. 00 is in the middle, FF is fully wide.", "XMWFF = fully wide"}, {"ModFX to reverb", "Sends the modulation effect into the reverb as well. " AMOUNT, "XMR40 = a little"},
  {"Delay time", "Time between the echoes. First digit: left side. Second digit: right side. Each number is one step.", "XDT34 = 3 steps left, 4 right"}, {"Delay feedback", "How many times the echo repeats. Higher values go on for longer.", "XDF80 = fades over a few echoes"},
  {"Delay stereo width", "How wide the echoes sound. 00 is in the middle, FF is fully wide.", "XDWFF = fully wide"}, {"Delay to reverb", "Sends the echoes into the reverb as well. " AMOUNT, "XDR40 = a little"},
  {"Reverb size", "Size of the room. Small values sound like a small room, FF like a huge hall.", "XRS30 = small room"}, {"Reverb decay", "How long the reverb rings before it fades.", "XRDC0 = long tail"},
  {"Reverb movement depth", "How much the pitch of the reverb drifts. A little sounds rich, a lot sounds seasick.", "XRM10 = subtle"}, {"Reverb movement speed", "How fast the pitch of the reverb drifts.", "XRF40 = slow"},
  {"Reverb stereo width", "How wide the reverb sounds. 00 is in the middle, FF is fully wide.", "XRWFF = fully wide"}, {"Reverb freeze", "Holds the reverb as it is now, so it rings on without end. 00 lets it fade again.", "XRZ01 = freeze, XRZ00 = release"},
  {"ModFX volume", "Volume of the modulation effect in the mix. " LEVEL, "VMXE0 = normal"}, {"Delay volume", "Volume of the echoes in the mix. " LEVEL, "VDEE0 = normal"}, {"Reverb volume", "Volume of the reverb in the mix. " LEVEL, "VREE0 = normal"},
  {"Track 1 volume", "", "VT1E0 = normal, VT100 = silent"}, {"Track 2 volume", "", "VT2E0 = normal, VT200 = silent"}, {"Track 3 volume", "", "VT3E0 = normal, VT300 = silent"}, {"Track 4 volume", "", "VT4E0 = normal, VT400 = silent"},
  {"Track 5 volume", "", "VT5E0 = normal, VT500 = silent"}, {"Track 6 volume", "", "VT6E0 = normal, VT600 = silent"}, {"Track 7 volume", "", "VT7E0 = normal, VT700 = silent"}, {"Track 8 volume", "", "VT8E0 = normal, VT800 = silent"},
  {"DJ filter", "One knob that filters the whole mix. 80 is off. On one side it takes away the highs, on the other the lows.", "DJC80 = off"},
  {"Input volume", "Volume of the microphone or line input. " LEVEL, "VIN00 = silent"}, {"Input to modFX", "Sends the input into the modulation effect. " AMOUNT, "IMX40 = a little"}, {"Input to delay", "Sends the input into the delay. " AMOUNT, "IDE40 = a little"}, {"Input to reverb", "Sends the input into the reverb. " AMOUNT, "IRE40 = a little"},
  {"Input 2 volume", "Volume of the second input channel. " LEVEL, "VI200 = silent"}, {"Input 2 to modFX", "Sends the second input into the modulation effect. " AMOUNT, "IM240 = a little"}, {"Input 2 to delay", "Sends the second input into the delay. " AMOUNT, "ID240 = a little"}, {"Input 2 to reverb", "Sends the second input into the reverb. " AMOUNT, "IR240 = a little"},
  {"USB input volume", "Volume of sound that comes in over USB. " LEVEL, "USB00 = silent"}, {"DJ filter resonance", "Makes the edge of the DJ filter ring. Higher is sharper.", "DJR40 = a bit of edge"}, {"DJ filter type", "Picks what the two sides of the DJ filter do. 00: cut highs / cut lows. 01: cut highs / notch. 02: notch / cut lows.", "DJT00 = the usual one"},
  {"Mix EQ", "Uses one of the stored EQs for the whole mix. 80 or higher goes back to the mix's own EQ.", "EQM03 = use EQ 03"}, {"Instrument EQ", "Uses one of the stored EQs for this note. 80 or higher goes back to the instrument's own EQ.", "EQI03 = use EQ 03"},
  {"Instrument", "Plays this row with another instrument than the one in column I.", "INS03 = use instrument 03"}, {"Repeat until", "Goes after Repeat in the same column: the value at which the ramp stops.", "REP10, then RTOF0 = climb up to F0"},
  {"Arpeggio setup", "How an arpeggio runs. Second digit: ticks per note. First digit: 0 up, 1 down, 2 up and down, 3 random. Add 4 for each extra octave.", "ARC12 = down, 2 ticks per note"},
  {"Global groove", "Switches all tracks to a groove at once.", "GGR01 = all tracks use groove 01"}, {"Next track", "Plays this note with another instrument on the track to the right. Good for layering. Does not work on track 8.", "NXT05 = instrument 05 plays along"},
  {"Reverb shimmer", "Adds a high, glassy sound to the reverb. " AMOUNT, "XRH30 = a touch"}, {"ModFX type", "Picks the modulation effect: 0 chorus, 1 phaser, 2 flanger, 3 comb.", "XMT01 = phaser"}, {"OTT amount", "How much of the OTT compressor you hear. It makes everything loud and bright.", "OTT40 = some"},
  {"OTT color", "Shifts the OTT compressor between dark and bright. 80 is neutral.", "OTC80 = neutral"}, {"OTT time", "How fast the OTT compressor reacts. 80 is normal.", "OTI80 = normal"},
  {"Micro timing", "Moves this row a tiny bit, in eighths of a tick. 01-7F is later, 80-FF is earlier. Good for a human feel.", "MTT08 = 1 tick late, MTTF8 = 1 tick early"}};

// instrument commands, by the name shown in the list. Most of them add to what the instrument is set to
static const struct { const char* code; Info i; bool add; } INST[] = {
  {"VOL", {"Volume", "Makes this note louder or quieter.", ""}, true}, {"PIT", {"Pitch", "Moves the note up or down, one key per number.", ""}, true}, {"FIN", {"Fine tune", "Detunes the note by less than a key. Good for a fatter sound.", ""}, true},
  {"OSC", {"Wave shape", "Picks another basic sound for this note.", ""}, false}, {"PLY", {"Play mode", "How the sample plays: forward, backward, looped and so on.", "PLY01 = backward"}, false}, {"ALG", {"FM algorithm", "How the four FM operators are connected.", ""}, false}, {"CRD", {"Chord", "Picks one of the 16 chords of the instrument.", "CRD01 = chord 01"}, false},
  {"SIZ", {"Size", "Changes the width or position of the wave.", ""}, true}, {"MUL", {"Mult", "Repeats the wave inside itself, which adds bright overtones.", ""}, true}, {"WRP", {"Warp", "Bends the wave out of shape.", ""}, true}, {"SCN", {"Scan", "Moves through the wave.", ""}, true},
  {"TBR", {"Timbre", "The main tone control of this synth. What it does depends on the shape.", ""}, true}, {"COL", {"Color", "The second tone control of this synth. What it does depends on the shape.", ""}, true}, {"DEG", {"Degrade", "Lowers the sound quality for a crunchy, old sampler feel.", ""}, true}, {"RED", {"Redux", "Lowers the bit depth, which adds grit and noise.", ""}, true},
  {"STA", {"Sample start", "Starts later in the sample.", ""}, true}, {"LOP", {"Loop start", "Where the loop begins.", ""}, true}, {"LEN", {"Length", "How much of the sample plays.", ""}, true}, {"SLI", {"Slice", "Plays one slice of a chopped sample, such as one drum of a kit.", "SLI02 = the third slice"}, false},
  {"FM1", {"FM mod 1", "The first modulation knob of the FM synth.", ""}, true}, {"FM2", {"FM mod 2", "The second modulation knob of the FM synth.", ""}, true}, {"FM3", {"FM mod 3", "The third modulation knob of the FM synth.", ""}, true}, {"FM4", {"FM mod 4", "The fourth modulation knob of the FM synth.", ""}, true},
  {"CVO", {"Chord shift", "Balances the voices of the chord.", ""}, true}, {"SWM", {"Swarm", "Detunes the voices against each other. More is thicker.", ""}, true}, {"WID", {"Stereo width", "Spreads the voices left and right.", ""}, true}, {"SUB", {"Sub oscillator", "Adds a deep tone below the chord.", ""}, true},
  {"FIL", {"Filter type", "Picks another filter for this note.", "FIL01 = lowpass, FIL00 = off"}, false}, {"FLT", {"Filter type", "Picks another filter for this note.", "FLT01 = lowpass, FLT00 = off"}, false}, {"CUT", {"Filter cutoff", "Where the filter starts to work. With a lowpass, lower is darker.", ""}, true}, {"RES", {"Filter resonance", "Makes the edge of the filter ring and whistle.", ""}, true},
  {"AMP", {"Drive", "Pushes the sound harder, for more grit.", ""}, true}, {"LIM", {"Limiter type", "What happens when the sound is too loud: clip, fold, wrap and so on.", "LIM00 = clip"}, false}, {"PAN", {"Pan", "Moves the sound to the left or right.", ""}, true}, {"DRY", {"Dry volume", "Volume of the sound itself, without its effects.", ""}, true},
  {"SMX", {"Send to modFX", "Sends more of this sound into the chorus, phaser or flanger.", ""}, true}, {"SDL", {"Send to delay", "Sends more of this sound into the echoes.", ""}, true}, {"SRV", {"Send to reverb", "Sends more of this sound into the reverb.", ""}, true},
  {"SNC", {"Wave position", "Where in its wave the sound starts. Changes the click at the beginning.", ""}, false}, {"TRG", {"Trigger", "Strikes the model again. Any value above 00.", "TRG01 = strike"}, false}, {"ERR", {"Error", "Changes the pitch and the sound at random on every trigger, like a broken machine.", "ERR10 = slightly broken"}, false},
  {"MPG", {"MIDI program", "Switches the connected device to another sound.", "MPG05 = sound 5"}, false}, {"MPB", {"MIDI pitch bend", "Sends a pitch bend to the connected device.", ""}, false}, {"ADD", {"Add a note", "Also sends a second note, this many keys higher.", "ADD07 = a fifth above"}, false}, {"CHD", {"Add a chord", "Also sends two higher notes. Each digit is one of them, in keys.", "CHD47 = major chord"}, false}};

FxInfo fxInfo(u8 c, const u8* ins, bool tbl) {
  FxInfo o; o.code = fxName(c, ins);
  if (c < F_COUNT) {
    o.name = SEQ[c].name; o.text = SEQ[c].text; o.ex = SEQ[c].ex; if (c >= F_VT1 && c <= F_VT8) o.text = "Volume of this track in the mixer. " LEVEL;
    if (tbl) {  // a few work differently inside a table
      if (c == F_HOP) { o.text = "Jumps to another row of the table. Second digit: the row. First digit: how many times, 0 is always."; o.ex = "HOP00 = loop the table"; }
      if (c == F_CHA) { o.text = "Chance that the things to the left of it happen. 00 is never, FF is always."; o.ex = "CHA80 = about half the time"; }
      if (c == F_TPO) { o.text = "Makes the song faster or slower while the table runs. 01-7F is faster, 80-FF slower."; o.ex = "TPO01 = 1 BPM faster per row"; }
      if (c == F_SNG) { o.text = "Jumps to another row of the song. Does not work inside a table."; o.ex = ""; } }
    return o;
  }
  if (!ins || ins[0] > 6 || c < 0x80) { o.name = "Instrument command"; o.text = "Pick an instrument first to see what this one does."; return o; }
  int i = c - 0x80;
  if (i >= 18 && i < 38) {
    int m = (i - 18) / 5, k = (i - 18) % 5, t = (ins[I_MOD + m * 6] >> 4) % 6; static const char* T[6] = {"envelope", "envelope", "drum envelope", "LFO", "triggered envelope", "tracking"};
    static const char* K[6][5] = {{"amount", "attack", "hold", "decay", "restart"}, {"amount", "attack", "decay", "sustain", "restart"}, {"amount", "peak", "body", "decay", "restart"}, {"amount", "wave", "trigger mode", "cycle length", "restart"}, {"amount", "attack", "hold", "decay", "restart"}, {"amount", "source", "low value", "high value", "restart"}};
    static const struct { const char *k, *t; } W[] = {{"amount", "How strongly it changes the sound."}, {"attack", "How long it takes to rise."}, {"hold", "How long it stays at the top."}, {"decay", "How long it takes to fall."}, {"sustain", "The level it stays at while the note is held."}, {"peak", "How hard the hit at the start is."}, {"body", "How long the hit lasts."}, {"wave", "Picks the shape of the movement."}, {"trigger mode", "0 runs freely, 1 restarts with each note, 2 holds, 3 runs once."}, {"cycle length", "How long one wave takes. Higher is slower."}, {"source", "What it follows: 0 the note, 1 and 2 how hard it is played."}, {"low value", "The result for the lowest input."}, {"high value", "The result for the highest input."}, {"restart", "Starts it again from the beginning."}};
    o.name = fmt("Mod %d: %s %s", m + 1, T[t], K[t][k]); for (auto& w : W) if (!strcmp(w.k, K[t][k])) o.text = w.t; bool abs = k == 4 || (t == 3 && (k == 1 || k == 2)) || (t == 5 && k == 1); if (!abs) o.ex = "01-7F = more, 80-FF = less"; return o;
  }
  for (auto& q : INST) if (o.code == q.code) { o.name = q.i.name; o.text = q.i.text; o.ex = q.add ? (o.code == "PIT" ? "PIT0C = an octave up, PITF4 = an octave down" : o.code == "PAN" ? "PAN40 = to the right, PANC0 = to the left" : "01-7F = more, 80-FF = less than the instrument") : q.i.ex; return o; }
  if (o.code.rfind("CC", 0) == 0) { o.name = "MIDI control " + o.code.substr(2); o.text = "Moves control " + o.code.substr(2) + " of this instrument on the connected device. Its number is set in the instrument."; o.ex = "01-7F = more, 80-FF = less"; return o; }
  o.name = "Unused command"; o.text = "This instrument has nothing in this slot."; return o;
}
