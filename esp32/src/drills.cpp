#include "drills.h"

#include "drill_art.h"

// Written in our own words from commonly taught public drills. Distances in yards; "A-zone" means the
// center scoring zone of an IPSC/USPSA target (an 8 in. circle or paper plate works too).

static const Drill PISTOL[] = {
    {DrillKind::PISTOL, "Bill Drill", "Six fast hits on one target from the holster.", "7 yd", "1 target, A-zone",
     6, "Hands relaxed at sides, holstered", 2.5f, "Good: under 2.5 s, all A-zone. Fast: under 2.0 s.",
     {"Set one target at 7 yards. Load 6 rounds and holster.",
      "Stand relaxed, hands at your sides. Press START and wait for the beep.",
      "On the beep, draw and fire 6 rounds into the A-zone as fast as you can keep them there.",
      "Let the sights tell you when to break each shot; don't shoot to a rhythm you can't see.",
      "Check the target. Any hit outside the A-zone means slow down next run.", nullptr},
     "Watch your first-shot time and your average split separately. They improve for different reasons."},
    {DrillKind::PISTOL, "El Presidente", "Turn, draw, two each on three targets, reload, repeat.", "10 yd",
     "3 targets, 1 yd apart", 12, "Back to targets, hands above shoulders", 10.0f,
     "Good: under 10 s clean. Strong: under 7 s.",
     {"Set 3 targets a yard apart at 10 yards. Load 6 rounds, one spare magazine on your belt.",
      "Stand facing away from the targets with your hands up above your shoulders.",
      "On the beep, turn, draw and fire 2 rounds on each target, left to right.",
      "Reload, then fire 2 more rounds on each target.",
      "Score it: Comstock hit factor (points / time) is the classic way.", nullptr},
     "Turn your head first, then your hips. Your eyes should find the first target before the gun does."},
    {DrillKind::PISTOL, "Failure drill (Mozambique)", "Two to the body, one to the head.", "7 yd",
     "1 target with head box", 3, "Holstered, hands at sides", 2.5f, "Good: under 2.5 s with the head shot hit.",
     {"Set one target with a head box at 7 yards. Load 3 rounds.",
      "On the beep, draw and fire 2 quick shots to the chest.",
      "Then slow down and fire 1 precise shot to the head box.",
      "A miss on the head counts as a fail, whatever the time.", nullptr},
     "Shift gears: the head shot needs a full sight picture even though the pair before it was fast."},
    {DrillKind::PISTOL, "Dot Torture", "Ten small dots, 50 rounds, pure fundamentals.", "3 yd",
     "Dot Torture sheet (10 x 2 in. dots)", 50, "Mixed: holster, ready, one hand", 0.0f,
     "Pass: all 50 in the dots. Then move back a yard.",
     {"Hang the sheet at 3 yards. No par: this is about accuracy only.",
      "Work through the dots as numbered: single slow shots, draws, pairs, strong-hand and weak-hand only.",
      "Any shot outside a dot ends the run. Note which dot.",
      "Once you can clean it, move back to 5 yards, then 7.", nullptr},
     "Use Listen mode or skip the timer. Patience beats speed here."},
    {DrillKind::PISTOL, "F.A.S.T.", "Two to the head box, reload, four to the body.", "7 yd",
     "3x5 in. head box + 8 in. circle", 6, "Holstered, 2 rounds in the gun, spare magazine on belt",
     5.0f, "Good: under 5 s clean. Expert: under 4 s. Each miss adds 1 s.",
     {"Set a target with a 3x5 in. box above an 8 in. circle at 7 yards.",
      "Load a magazine with 2 rounds; have a full spare on your belt.",
      "On the beep, draw and fire 2 into the small box.",
      "The gun runs empty: reload from the belt.",
      "Fire 4 into the circle. Add 1 s for each miss.", nullptr},
     "Tests draw, precision, reload and speed in one string. Repeat it cold at the start of each session."},
    {DrillKind::PISTOL, "Blake Drill", "Two quick hits on each of three targets.", "7 yd", "3 targets, 1 yd apart",
     6, "Holstered or low ready", 3.0f, "Good: under 3 s. Strong: under 2.5 s.",
     {"Set 3 targets a yard apart at 7 yards. Load 6 rounds.",
      "On the beep, fire 2 rounds on each target, left to right.",
      "Drive your eyes to the next target before the gun moves.",
      "Run it right to left as well.", nullptr},
     "Transitions are where time hides. Look at the split between targets in Review."},
    {DrillKind::PISTOL, "Draw to first shot", "One clean hit from the holster.", "7 yd", "1 target, A-zone", 1,
     "Hands at sides, holstered", 1.5f, "Good: 1.5 s. Strong: 1.2 s. Elite: under 1.0 s.",
     {"Load 1 round. Stand relaxed at 7 yards.",
      "On the beep, draw and fire one shot into the A-zone.",
      "Holster, reset and repeat 10 times. Note your best and average first shot.", nullptr},
     "Practice the draw dry first with the timer in Listen mode and par beeps set."},
    {DrillKind::PISTOL, "Controlled pairs", "Two shots, two sight pictures.", "7 yd", "1 target, A-zone", 2,
     "Low ready", 1.2f, "Good: pair under 1.2 s with a split under 0.30 s.",
     {"Load 2 rounds and start at low ready.",
      "On the beep, fire 2 shots, seeing the sights settle before the second one.",
      "Check your split in Review. Aim for consistent, not just fast.", nullptr},
     "If the split is fast but the hits wander, you are shooting the recoil, not the sights."},
    {DrillKind::PISTOL, "Reload drill (1-R-1)", "Shot, empty-gun reload, shot.", "7 yd", "1 target, A-zone", 2,
     "Gun on target, 1 round loaded", 3.0f, "Good: under 3 s total; reload split under 2 s.",
     {"Load a magazine with 1 round. Put a full spare on your belt.",
      "On the beep, fire 1 shot. The slide locks back.",
      "Reload and fire 1 more shot.",
      "The split between shot 1 and 2 is your reload time.", nullptr},
     "Bring the gun back toward your face, not down to your belly, so your eyes stay on the target."},
    {DrillKind::PISTOL, "Five by five", "Five shots, 5 yards, a 5 in. circle, 5 seconds.", "5 yd", "5 in. circle",
     5, "Holstered", 5.0f, "Pass: all 5 inside the circle in 5 s or less.",
     {"Set a 5 in. circle at 5 yards. Load 5 rounds.",
      "On the beep, draw and fire 5 shots into the circle.",
      "All 5 in and under par is a pass. Anything else is a fail.", nullptr},
     "A good cold-start test. Shoot it once at the start of a session and log it."},
    {DrillKind::PISTOL, "Accelerator", "Same shots, three distances: change pace with the target.",
     "3, 7 and 15 yd", "3 targets at different distances", 6, "Holstered", 4.0f,
     "Good: under 4 s with all A-zone hits.",
     {"Set targets at 3, 7 and 15 yards.", "On the beep, fire 2 on the near target, 2 on the middle, 2 on the far.",
      "Speed up on the near one and slow down for the far one.",
      "Check that your splits get longer as the targets get further away.", nullptr},
     "Your splits should change with difficulty. If they don't, you are shooting to a rhythm."},
    {DrillKind::PISTOL, "Strong hand only", "Shoot with your dominant hand only.", "7 yd", "1 target, A-zone", 3,
     "Low ready, strong hand only", 3.0f, "Good: under 3 s, all A-zone.",
     {"Load 3 rounds. Hold the gun in your strong hand only, at low ready.",
      "On the beep, raise and fire 3 shots.", "Keep a firm grip and a slight cant if it helps.", nullptr},
     "Grip pressure matters more one-handed. Squeeze before the beep."},
    {DrillKind::PISTOL, "Weak hand only", "Shoot with your support hand only.", "7 yd", "1 target, A-zone", 3,
     "Low ready, support hand only", 4.0f, "Good: under 4 s, all A-zone.",
     {"Load 3 rounds. Move the gun to your support hand at low ready.",
      "On the beep, raise and fire 3 shots.", "Slow down until all three are hits, then trim the time.", nullptr},
     "Close the dominant eye if your support side doesn't line up naturally."},
    {DrillKind::PISTOL, "Target transitions", "One shot each on two targets, back and forth.", "7 yd",
     "2 targets, 2 yd apart", 4, "Low ready", 2.0f, "Good: under 2 s, transitions under 0.35 s.",
     {"Set 2 targets 2 yards apart. Load 4 rounds.",
      "On the beep, fire 1 shot on each target, then back again (L-R-L-R).",
      "Look at the transition splits in Review.", nullptr},
     "Move your eyes first, then the gun. Stop the gun on the target; don't sweep through it."},
    {DrillKind::PISTOL, "Distance ladder", "Same drill as you move back.", "3 to 25 yd", "1 target, A-zone", 2,
     "Low ready", 0.0f, "Track hits and first-shot time at each distance.",
     {"Fire 2 rounds at 3, 5, 7, 10, 15 and 25 yards: one timed string per distance.",
      "Start each string on the beep from low ready.",
      "Name each string with its distance in Review so you can compare later.", nullptr},
     "Find the distance where your hits fall off. That's next session's focus."},
    {DrillKind::PISTOL, "Hands-up start", "Draw from a surrender position.", "7 yd", "1 target, A-zone", 2,
     "Hands up at head height", 2.0f, "Good: pair under 2 s.",
     {"Load 2 rounds. Stand with your hands up at head height.", "On the beep, draw and fire 2 rounds.",
      "Compare with your normal draw time.", nullptr},
     "Drive the strong hand straight down to the grip. Don't wind up."},
    {DrillKind::PISTOL, "Turn and draw", "Turn 90 or 180 degrees, then engage.", "7 yd", "1 target, A-zone", 2,
     "Facing left, right or away from the target", 2.5f, "Good: under 2.5 s.",
     {"Load 2 rounds and face 90 degrees away from the target.", "On the beep, turn, draw and fire 2 rounds.",
      "Alternate left, right and 180-degree turns.", "Keep the muzzle downrange during the turn.", nullptr},
     "Only practice turns where your range allows them, and keep the gun holstered until you face the target."},
    {DrillKind::PISTOL, "Step off the line", "Move to the side while you draw.", "7 yd", "1 target, A-zone", 2,
     "Holstered", 2.5f, "Good: under 2.5 s with A-zone hits.",
     {"Load 2 rounds. Stand at 7 yards.", "On the beep, take a big step left or right while you draw.",
      "Fire 2 rounds once you're stable.", "Alternate directions.", nullptr},
     "Plant your feet for the shots at first; shoot while moving once that's solid."},
    {DrillKind::PISTOL, "Head box at 7", "One precise shot on a small target.", "7 yd", "3x5 in. head box", 1,
     "Low ready", 1.5f, "Good: hit in under 1.5 s.",
     {"Load 1 round. Start at low ready.", "On the beep, fire 1 shot into the head box.",
      "Repeat 10 times and count your hits.", nullptr},
     "A miss here costs more than a slow hit. Wait for the sights."},
    {DrillKind::PISTOL, "Dry fire: draw and press", "No ammo: draw, aim, press with par beeps.", "Any", "Small dot on a wall",
     0, "Holstered, EMPTY gun, no ammo in the room", 1.5f, "Clean press with no dot movement by the par beep.",
     {"Unload. Put all ammunition in another room. Check twice.",
      "The drill sets a 1.5 s par beep. Use the Dry fire detection preset so the mic hears the click.",
      "On the beep, draw and press the trigger on the dot before the par beep.",
      "Watch the front sight: it should not move when the trigger breaks.",
      "Do 10 to 20 reps. Lower the par as it gets easy.", nullptr},
     "Dry fire builds most of your draw and trigger skill at home. Use the Dry fire detection preset to catch the click."},
};

static const Drill RIFLE[] = {
    {DrillKind::RIFLE, "Zero check", "Confirm your zero with a slow group.", "50 or 100 yd", "Small aiming dot", 5,
     "Prone or bench, supported", 0.0f, "Group centered on the dot, size within your rifle's normal.",
     {"Set a small aiming dot at your zero distance.", "Fire 5 slow shots, letting the barrel settle between them.",
      "Measure the group and its center relative to the dot.",
      "Adjust only if the group center is off. Confirm with 3 more.", nullptr},
     "Do this before any timed work. Speed on an unconfirmed zero is wasted ammo."},
    {DrillKind::RIFLE, "Ready-up", "Low ready to one hit, fast.", "25 yd", "1 target, A-zone", 1,
     "Low ready, safety on", 1.2f, "Good: under 1.2 s. Strong: under 0.9 s.",
     {"Load and start at low ready with the safety on.", "On the beep, mount the rifle, disengage the safety and fire 1 shot.",
      "Repeat 10 times and note your average.", nullptr},
     "The stock should meet your shoulder and cheek together. Don't bring your head down to the rifle."},
    {DrillKind::RIFLE, "Rifle Bill Drill", "Six fast hits with a carbine.", "25 yd", "1 target, A-zone", 6,
     "Low ready", 2.5f, "Good: under 2.5 s, all A-zone. Strong: under 2.0 s.",
     {"Load 6 rounds. Start at low ready.", "On the beep, mount and fire 6 rounds into the A-zone.",
      "Drive the rifle into your shoulder so the dot or post returns on its own.", nullptr},
     "Push forward on the handguard to manage recoil; don't just hang on the grip."},
    {DrillKind::RIFLE, "Hammers", "Two fast shots on one sight picture.", "15 yd", "1 target, A-zone", 2,
     "Low ready", 1.2f, "Good: pair under 1.2 s, split under 0.25 s.",
     {"Load 2 rounds. Start at low ready.", "On the beep, fire 2 shots as fast as you can on one sight picture.",
      "Look at the split in Review.", nullptr},
     "Only use hammers close. Beyond 15 yards, confirm the sight between shots (controlled pair)."},
    {DrillKind::RIFLE, "Failure drill", "Two to the body, one to the head, with a carbine.", "15 yd",
     "1 target with head box", 3, "Low ready", 2.0f, "Good: under 2 s with the head shot hit.",
     {"Load 3 rounds. Start at low ready.", "On the beep, fire 2 to the chest.",
      "Then 1 precise shot to the head box.", nullptr},
     "Know your sight offset at close range: the bore sits below the optic."},
    {DrillKind::RIFLE, "Three-target transitions", "One hit on each of three targets.", "25 yd", "3 targets, 2 yd apart",
     3, "Low ready", 2.0f, "Good: under 2 s with transitions under 0.4 s.",
     {"Set 3 targets 2 yards apart at 25 yards. Load 3 rounds.", "On the beep, fire 1 shot on each target, left to right.",
      "Run it right to left too.", nullptr},
     "Turn from your hips and keep the rifle mounted. Look first, then move the rifle."},
    {DrillKind::RIFLE, "Rifle reload (1-R-1)", "Shot, empty reload, shot.", "25 yd", "1 target, A-zone", 2,
     "Mounted, 1 round loaded", 4.0f, "Good: under 4 s. Strong: under 3 s.",
     {"Load a magazine with 1 round, spare on your belt.", "On the beep, fire 1 shot; the bolt locks back.",
      "Reload, release the bolt and fire 1 more.", nullptr},
     "Keep the rifle in your shoulder during the reload so you're ready the moment it's done."},
    {DrillKind::RIFLE, "Rifle to pistol transition", "The rifle goes down; finish with the pistol.", "7 yd",
     "1 target, A-zone", 2, "Rifle mounted, 1 round in the rifle", 3.0f, "Good: under 3 s.",
     {"Load 1 round in the rifle and a loaded pistol in your holster.", "On the beep, fire 1 rifle shot. Simulate it going empty.",
      "Let the rifle hang on its sling, draw the pistol and fire 1 shot.", "Use a sling that keeps the rifle clear of the draw.", nullptr},
     "Only practice this with a sling, and only where your range allows pistols and rifles together."},
    {DrillKind::RIFLE, "Standing to kneeling", "Change position between shots.", "50 yd", "1 target, A-zone", 4,
     "Standing, rifle mounted", 6.0f, "Good: under 6 s with all hits.",
     {"Load 4 rounds. Start standing and mounted.", "On the beep, fire 2 standing.",
      "Drop to kneeling and fire 2 more.", nullptr},
     "Plant the knee and build the position before you shoot. A stable position is faster than a rushed shot."},
    {DrillKind::RIFLE, "Get down to prone", "Standing to prone, one precise hit.", "100 yd", "Small target or plate",
     1, "Standing, low ready", 7.0f, "Good: under 7 s. Strong: under 5 s.",
     {"Load 1 round. Start standing at low ready.", "On the beep, get into prone and fire 1 precise shot.",
      "Repeat, alternating sides you drop to.", nullptr},
     "Drop to your knees, then fall forward onto your support hand. Practice it dry first."},
    {DrillKind::RIFLE, "Barricade sides", "Shoot from both sides of cover.", "50 yd", "1 target, A-zone", 4,
     "Behind a barricade, mounted", 8.0f, "Good: under 8 s with all hits.",
     {"Stand behind a barricade or post. Load 4 rounds.", "On the beep, fire 2 from the right side.",
      "Move to the left side and fire 2 more.", "Expose as little of yourself as you can.", nullptr},
     "Brace the handguard on the barricade, not the barrel."},
    {DrillKind::RIFLE, "Support-side shoulder", "Switch shoulders and shoot.", "25 yd", "1 target, A-zone", 2,
     "Mounted, strong side", 4.0f, "Good: under 4 s.",
     {"Load 2 rounds. Start mounted on your strong shoulder.", "On the beep, switch to your support shoulder and fire 2.",
      "Switch back between runs.", nullptr},
     "Close the strong eye if you need to. Practice the switch dry first."},
    {DrillKind::RIFLE, "Near and far", "Change pace between a close and a far target.", "25 and 100 yd",
     "1 target at each distance", 4, "Low ready", 5.0f, "Good: under 5 s, all hits.",
     {"Set one target at 25 yards and one at 100.", "On the beep, fire 2 fast on the near target.",
      "Then 2 slow, careful shots on the far one.", nullptr},
     "Your splits should slow down noticeably on the far target. Check them in Review."},
    {DrillKind::RIFLE, "Distance ladder", "Two hits at each distance.", "25 to 200 yd", "Steel or paper at each distance",
     2, "Low ready", 0.0f, "Track first-shot time and hits at each step.",
     {"Fire 2 rounds at 25, 50, 100 and 200 yards (whatever your range has), one string per distance.", "Start each string on the beep.",
      "Name each string with its distance in Review.", nullptr},
     "Learn your holdovers. Write them down and check them here."},
    {DrillKind::RIFLE, "Offhand slow fire", "Ten careful standing shots.", "100 yd", "Small bullseye", 10,
     "Standing, unsupported", 0.0f, "Good: all 10 in a 6 in. circle. Then shrink the circle.",
     {"Load 10 rounds. Stand with no support.", "Take each shot slowly, breaking it as the sights settle.",
      "If the sights wander, lower the rifle and start the shot again.", nullptr},
     "Offhand is the hardest position. A little every session builds a lot of skill."},
    {DrillKind::RIFLE, "Cold bore shot", "Your first shot of the day, on demand.", "100 yd or more",
     "Small target or plate", 1, "Prone, rifle loaded", 0.0f, "One hit on a small target, first try.",
     {"Make this the first shot of the session, with a clean, cold barrel.", "Get set up, then fire 1 shot.",
      "Log where it hit compared to your zero.", nullptr},
     "Over many sessions this tells you where your rifle's first shot really goes."},
    {DrillKind::RIFLE, "Sitting rapid fire", "Ten shots with a reload, against the clock.", "200 yd",
     "Bullseye target", 10, "Standing, then drop to sitting", 60.0f, "Finish inside 60 s with all 10 on the target.",
     {"Load 2 rounds, with a spare magazine of 8.", "On the beep, sit, fire 2, reload and fire 8 more.",
      "All 10 must be on the target inside the par.", nullptr},
     "This follows the standard high-power rapid sitting string. Practice the sit-down and the reload dry."},
    {DrillKind::RIFLE, "Prone rapid fire", "Ten shots prone with a reload.", "300 yd", "Bullseye target", 10,
     "Standing, then drop to prone", 70.0f, "Finish inside 70 s with all 10 on the target.",
     {"Load 2 rounds, with a spare magazine of 8.", "On the beep, get into prone, fire 2, reload and fire 8 more.",
      "All 10 must be on the target inside the par.", nullptr},
     "Build the same position every time. Your natural point of aim should be on the target before you fire."},
    {DrillKind::RIFLE, "Malfunction clear", "Click, tap, rack, fire.", "25 yd", "1 target, A-zone", 1,
     "Mounted, dummy round in the chamber", 3.0f, "Good: under 3 s from the click to a hit.",
     {"Load a dummy round (or none) into the chamber with a live magazine.",
      "On the beep, press the trigger: click.", "Tap the magazine, rack the charging handle, and fire 1 shot.", nullptr},
     "Use proper dummy rounds, never a live round you've marked."},
    {DrillKind::RIFLE, "Dry fire: mount and press", "No ammo: mount, aim, press on the beep.", "Any",
     "Small dot on a wall", 0, "Low ready, EMPTY rifle, no ammo in the room", 1.2f,
     "Clean press with no reticle movement by the par beep.",
     {"Unload. Put all ammunition in another room. Check twice.", "The drill sets a 1.2 s par beep.",
      "On the beep, mount the rifle and press the trigger on the dot before the par beep.",
      "Watch the reticle: it should not move as the trigger breaks.", "Do 10 to 20 reps.", nullptr},
     "Use the Dry fire detection preset to pick up the click."},
};

// Pictures: the overview card first, then one per step (see tools/drill_art.py).
static const uint8_t PISTOL_ART[][8] = {
    {ART_TARGET, ART_TARGET, ART_TIMER, ART_DRAW, ART_AIM, ART_CHECK},
    {ART_THREE, ART_THREE, ART_HANDS_UP, ART_TURN, ART_RELOAD, ART_CHECK},
    {ART_TARGET_HEAD, ART_HOLSTER, ART_DRAW, ART_TARGET_HEAD, ART_CHECK},
    {ART_DOTS, ART_DOTS, ART_ONE_HAND, ART_CHECK, ART_DISTANCE},
    {ART_HEADBOX, ART_HEADBOX, ART_HOLSTER, ART_DRAW, ART_RELOAD, ART_CHECK},
    {ART_THREE, ART_THREE, ART_TIMER, ART_TRANSITION, ART_REPEAT},
    {ART_DRAW, ART_HANDS_SIDES, ART_DRAW, ART_REPEAT},
    {ART_AIM, ART_LOW_READY, ART_AIM, ART_SPLITS},
    {ART_RELOAD, ART_RELOAD, ART_AIM, ART_RELOAD, ART_SPLITS},
    {ART_CIRCLE, ART_CIRCLE, ART_DRAW, ART_PAR},
    {ART_NEAR_FAR, ART_DISTANCE, ART_THREE, ART_NEAR_FAR, ART_SPLITS},
    {ART_ONE_HAND, ART_LOW_READY, ART_ONE_HAND, ART_TARGET},
    {ART_WEAK_HAND, ART_LOW_READY, ART_WEAK_HAND, ART_TARGET},
    {ART_TRANSITION, ART_TRANSITION, ART_TIMER, ART_SPLITS},
    {ART_DISTANCE, ART_DISTANCE, ART_LOW_READY, ART_CHECK},
    {ART_HANDS_UP, ART_HANDS_UP, ART_DRAW, ART_SPLITS},
    {ART_TURN, ART_TURN, ART_DRAW, ART_REPEAT, ART_HOLSTER},
    {ART_STEP, ART_HOLSTER, ART_STEP, ART_AIM, ART_REPEAT},
    {ART_HEADBOX, ART_LOW_READY, ART_HEADBOX, ART_REPEAT},
    {ART_DRY_DOT, ART_UNLOAD, ART_PAR, ART_DRY_DOT, ART_AIM, ART_REPEAT},
};
static const uint8_t RIFLE_ART[][8] = {
    {ART_GROUP, ART_BENCH, ART_GROUP, ART_CHECK, ART_GROUP},
    {ART_RIFLE_LOW, ART_RIFLE_LOW, ART_RIFLE_AIM, ART_REPEAT},
    {ART_RIFLE_AIM, ART_RIFLE_LOW, ART_RIFLE_AIM, ART_TARGET},
    {ART_RIFLE_AIM, ART_RIFLE_LOW, ART_RIFLE_AIM, ART_SPLITS},
    {ART_TARGET_HEAD, ART_RIFLE_LOW, ART_RIFLE_AIM, ART_TARGET_HEAD},
    {ART_THREE, ART_THREE, ART_RIFLE_AIM, ART_REPEAT},
    {ART_RIFLE_RELOAD, ART_RIFLE_RELOAD, ART_RIFLE_AIM, ART_RIFLE_RELOAD},
    {ART_RIFLE_PISTOL, ART_HOLSTER, ART_RIFLE_AIM, ART_RIFLE_PISTOL, ART_RIFLE_PISTOL},
    {ART_KNEEL, ART_RIFLE_AIM, ART_TARGET, ART_KNEEL},
    {ART_PRONE, ART_RIFLE_LOW, ART_PRONE, ART_REPEAT},
    {ART_BARRICADE, ART_BARRICADE, ART_RIFLE_AIM, ART_BARRICADE, ART_BARRICADE},
    {ART_SHOULDER, ART_RIFLE_AIM, ART_SHOULDER, ART_REPEAT},
    {ART_NEAR_FAR, ART_DISTANCE, ART_NEAR_FAR, ART_FAR},
    {ART_DISTANCE, ART_DISTANCE, ART_TIMER, ART_CHECK},
    {ART_BULLSEYE, ART_RIFLE_AIM, ART_BULLSEYE, ART_RIFLE_LOW},
    {ART_BENCH, ART_BENCH, ART_FAR, ART_CHECK},
    {ART_BULLSEYE, ART_RIFLE_RELOAD, ART_KNEEL, ART_PAR},
    {ART_PRONE, ART_RIFLE_RELOAD, ART_PRONE, ART_PAR},
    {ART_MALFUNCTION, ART_RIFLE_RELOAD, ART_TIMER, ART_MALFUNCTION},
    {ART_RIFLE_AIM, ART_RIFLE_UNLOAD, ART_PAR, ART_RIFLE_AIM, ART_GROUP, ART_REPEAT},
};

namespace Drills {
const Drill *list(DrillKind kind, int &count) {
    if (kind == DrillKind::PISTOL) {
        count = sizeof(PISTOL) / sizeof(PISTOL[0]);
        return PISTOL;
    }
    count = sizeof(RIFLE) / sizeof(RIFLE[0]);
    return RIFLE;
}

uint8_t art(DrillKind kind, int index, int card) {
    if (card < 0 || card > 7 || index < 0 || index >= 20) return 0;
    return kind == DrillKind::PISTOL ? PISTOL_ART[index][card] : RIFLE_ART[index][card];
}

bool unpackArt(uint8_t a, int layer, uint8_t *dst) {
    if (!a || a > ART_COUNT) return false;
    const DrillArt &d = DRILL_ART[a - 1];
    const uint8_t *src = layer ? d.accent : d.ink;
    size_t len = layer ? d.accentLen : d.inkLen;
    if (!src) return false;
    const size_t total = (ART_W + 1) / 2 * ART_H;
    size_t o = 0;
    for (size_t i = 0; i < len;) {
        uint8_t h = src[i++];
        if (h < 128) {
            size_t n = h + 1;
            if (o + n > total || i + n > len) return false;
            memcpy(dst + o, src + i, n);
            i += n;
            o += n;
        } else {
            size_t n = 257 - h;
            if (o + n > total || i >= len) return false;
            memset(dst + o, src[i++], n);
            o += n;
        }
    }
    return o == total;
}

String videoUrl(DrillKind kind, const Drill &d) {
    String q = String(d.name) + (kind == DrillKind::PISTOL ? " pistol" : " rifle") + " drill";
    String out = "https://www.youtube.com/results?search_query=";
    for (size_t i = 0; i < q.length(); i++) {
        char c = q[i];
        if (isalnum((unsigned char)c)) out += c;
        else if (c == ' ') out += '+';
        else {
            char b[4];
            snprintf(b, sizeof b, "%%%02X", (unsigned char)c);
            out += b;
        }
    }
    return out;
}
}  // namespace Drills
