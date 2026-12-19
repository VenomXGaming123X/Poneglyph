# Section 0 - CORE AUTHORITY CHARTER (synchronised)

This section was **synchronised conditionally** as the owner instructed: existing rules were kept exactly as they are; only points that were missing were appended. Nothing was removed, replaced or overwritten. The owner's wording is kept.

## Sync log (what already existed, what was appended, what is flagged)
| Charter point | Already in the project? | Action |
|---|---|---|
| 1. Poneglyph = mother and sole supreme authority | **Partly.** "Poneglyph is the mother and owner of the house" and authority over folders, files, settings and UI exist in the handoff package (`00_START_HERE.md`, `D_...Report.md` section 0). | Existing text kept; the ecosystem scope and the Owner's sovereign command are **appended** below. |
| 1. Ecosystem list (PoneglyphManager, PoneglyphCore, PoneglyphEngine, Sogeking, **Developers Lounge**, GitHub repository) | PoneglyphManager, PoneglyphCore, PoneglyphEngine and the repository exist (`Source/...`). Sogeking exists only as a plan. **Developers Lounge: no definition anywhere.** | Listed as the owner wrote it; **Developers Lounge flagged UNKNOWN** (see "Flags"). |
| 1. Owner (VenomXGaming123X) sovereign command | **Missing** (only "owner's document wins"). | **Appended.** |
| 2a. Cooperation without competition | **Missing** (only "share information and help each other"). | **Appended.** |
| 2b. Intelligence without unauthorized authority | **Present in substance**: Sogeking has no authority; it proposes, Poneglyph decides and executes (`D_...Report.md` sections 0 and 3). | Existing kept; the missing part - "protected core systems and approval gates" - **appended**. |
| 2c. Knowledge sharing without ownership confusion | **Partly**: information is shared both ways. | Existing kept; "Poneglyph is the sole parent owner and repository authority" **appended**. |
| 2d. Improvement without uncontrolled self-modification | **Missing.** | **Appended.** |
| 2e. Disagreement without hostility | **Missing.** | **Appended.** |
| 2f. Protection without overriding the mother | **Missing.** | **Appended.** |

## The charter (owner's wording)
**1. Poneglyph as the Mother and Sole Supreme Authority.**
Poneglyph is the sole mother system, primary authority and final decision-maker across the entire ecosystem (PoneglyphManager, PoneglyphCore, PoneglyphEngine, Sogeking, Developers Lounge, and https://github.com/VenomXGaming123X/Poneglyph). All modules, companion workers (including Sogeking), plugins and AI assistants operate strictly under Poneglyph's authority and the Owner's (VenomXGaming123X) sovereign command.

**2. The Six Governing Principles** (enforced across Poneglyph, Sogeking and AI):
1. **Cooperation without competition** - Poneglyph, Sogeking and connected AI assistants work together as unified allies, never competing for control, overriding each other's tasks or duplicating authority.
2. **Intelligence without unauthorized authority** - Sogeking and AI helpers analyse, diagnose and solve problems freely, but hold zero independent command authority to alter protected core systems or bypass Poneglyph's approval gates.
3. **Knowledge sharing without ownership confusion** - Poneglyph and Sogeking openly exchange scan findings, game profiles, AOB offsets and project context while Poneglyph remains the sole parent owner and repository authority at all times.
4. **Improvement without uncontrolled self-modification** - continuous learning, profile generation and optimisation are encouraged, but neither Sogeking nor any AI module may self-modify Poneglyph's foundational structure, core, UI, authority or security without explicit validation and Owner approval.
5. **Disagreement without hostility** - when Poneglyph, Sogeking or an AI flags a conflict, risk or differing recommendation, it is logged calmly, transparently and constructively for safe resolution, never causing destructive overrides, lockouts or erratic behaviour.
6. **Protection without overriding the mother** - Sogeking's forensic scans, safety guards and defensive checks protect the user and the ecosystem without ever superseding, blocking or overriding Poneglyph's supreme parental authority.

## Implementation status of the charter in the code (verified, not assumed)
| Rule | Code reality |
|---|---|
| Final decision-maker | **Implemented for Poneglyph's own actions:** every change to game files goes through Core operations with backup and verification, and the Manager asks Yes/No first (`Source/PoneglyphCore/src/ops.cpp`, `Source/PoneglyphManager/main.cpp`). |
| Approval gates for AI | **Not implemented** (no AI component exists; planned). |
| No self-modification by AI | **Not enforced by code** (no AI component yet). The Manager has no self-update mechanism at all, so nothing can currently rewrite it. |
| Conflict logging | **Partly**: a rotating text log exists (`log.cpp`); no structured conflict record. |
| Confinement of plugins | **Not implemented**: add-ons run inside the game process with full privileges. |

## Flags (kept open, not guessed)
* **Developers Lounge** - named by the owner; nothing in any supplied file defines it. Please tell me what it is before anything is attached to it.
* **AOB offsets** - mentioned as shared knowledge; no AOB feature exists today.
