# Engram

Engram is a practice trainer. It learns a level by sections on the real level, measures how well each section sticks, and recommends what to practise next.

- **Opt-in per level.** Tracking is off until you turn it on from the level page or the pause menu. A level with tracking off logs nothing.
- **Anchors are discovered.** Wherever you start attempts from again and again (a start position, a practice checkpoint, a saved checkpoint from another mod) becomes an anchor. Sections are the spans between anchors.
- **Retention, not just progress.** Each section has a rolling pass rate, a cold pass rate from your first attempts of each day, and a mastery state: new, acquiring, review or maintenance.
- **Recommendations.** Four schedules: blocked, interleaved review, backward chain and growing windows. The panel and a small practice-mode label name the anchor to start from next. You switch anchors yourself.
- **Your data.** Attempts are appended to a plain JSON Lines file per level, and can be exported as JSON.

Engram never changes input, physics, speed or hitboxes. In normal mode it only logs and draws nothing.

Platformer levels are not supported.
