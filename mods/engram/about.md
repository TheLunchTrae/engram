# Engram

Engram is a practice trainer, loosely inspired by [Blitzkrieg](https://github.com/ZhulinskiiDanil/blitzkrieg) and more dynamic. It needs no start positions, because it works out a level's sections from where you start your attempts, and it helps you identify the clicks and sections that give you trouble.

The [user guide](https://engram.traejks.dev) explains how to use it and how it works.

- **Opt-in per level.** Tracking is off until you turn it on from the level page or the pause menu. A level with tracking off logs nothing.
- **Anchors are discovered.** Wherever you start attempts from again and again (a start position, a practice checkpoint, a saved checkpoint from another mod) becomes an anchor. Sections are the spans between anchors.
- **Retention, not just progress.** Each section has a rolling pass rate, a cold pass rate from your first attempts of each day, and a mastery state: new, acquiring, review or maintenance.
- **Recommendations.** Four schedules: blocked, interleaved review, backward chain and growing windows. The panel and a small practice-mode label name the anchor to start from next. You switch anchors yourself.
- **Killer clicks.** In practice mode and from start positions, every press and release is logged. Once a section has enough passes, the panel ranks the clicks that kill you and says whether you click them early or late.
- **Cue helper.** In practice mode, a thin line and a tick mark where a killer click belongs. They fade as the section's pass rate rises.
- **Seeds.** On a level with random triggers, practice mode can start every attempt from a new random seed, from a kept seed, or from a case you saved under a name.
- **Your data.** Attempts and clicks are appended to plain JSON Lines files per level, and can be exported as JSON.

Engram never changes input, physics, speed or hitboxes. It sets a level's random seed only in practice mode, and only when you choose a seed option. In normal mode it only logs and draws nothing.

Engram needs the Engram Installer, which installs it and keeps it up to date. If Geode reports a missing dependency for Engram, install or enable the installer.

Platformer levels are not supported.
