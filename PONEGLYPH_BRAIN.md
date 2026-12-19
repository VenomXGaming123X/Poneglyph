# PoneglyphBrain (work in progress)

PoneglyphBrain is a small learning assistant for Poneglyph and Sogeking. Everything in it is written from scratch inside this project: no downloaded weights, no outside AI service, no outside model.

## What exists today
- **Vocabulary learner** - builds its own word list from Poneglyph's own docs, settings files and approved logs. The vocabulary file is SHA-256 protected.
- **Exact-answer tools** - when a question asks for a file hash, a PE header or an ini value, the real check runs on the file first and the answer comes from that result.
- **Privacy filter** - before anything is stored, user names, drive paths, IP addresses, e-mail addresses, access tokens and secret phrases are removed or refused.
- **Five-domain filter** - ordinary knowledge (game profiles, ini layouts, offsets, troubleshooting) may be learned automatically. Anything touching Structure, Core, UI, Authority or Security is kept in quarantine until the Owner approves it.
- **Learning network** - a compact transformer written from scratch, with hand-written learning steps that are checked against numerical differences in the tests.
- **Governed training** - training runs only when no game is open, you are not chatting, and the PC is idle (or the Owner presses "Train"). A new checkpoint that scores worse than the best one is rolled back automatically.

## Safety rules
- The game engine (`d3d9.dll`) never loads the Brain, so it costs a running game nothing.
- The Brain is a separate file (`PoneglyphBrain.dll`) loaded only when the Developers Lounge is opened.
- Nothing is recorded unless learning is switched on **and** confirmed. Nothing is sent anywhere.

## Where its files live
`%APPDATA%\Poneglyph\Brain\` holds `poneglyph_vocab.bin`, `training_buffer.jsonl`, `quarantine.jsonl` and the `checkpoints` folder.

## Developers Lounge
- Two panes, side by side: Poneglyph (how the app works, from its own documents) and Sogeking (checks on files). Talk to one or both.
- Attach any file by button or drop; it is inspected read-only.
- Internet is Off by default. With it On you can sign in with GitHub (token stored encrypted by Windows) and use github commands. The Owner account also needs the one-time 12-word phrase; only a salted one-way check value is stored.
- Learning is Off by default. When On, only verified tool answers are kept, after the privacy filter.

## Not built yet
Live chat rooms, online counters and a shared chat need a server, which Poneglyph does not have. The in-game exit prompt is not built.
