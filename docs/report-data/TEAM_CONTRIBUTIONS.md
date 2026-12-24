# Team contribution evidence

The proposal names Saad Muhammad Khan (503774) and Muhammad Kaif Bin Abubakr (502578), Section C. The repository identifies two groups of commits reachable from `9e33d13`. `git shortlog -sn HEAD` reports 47 under David de Rosier and 20 under Saad Muhammad Khan. The former is the inherited history. Counts measure Git attribution only.

| Member | Verified record | What is unresolved |
|---|---|---|
| Saad Muhammad Khan, 503774 | Named in proposal. Git author on 20 commits following baseline `ab51a94`, including `bb115e0` RV32IMA migration, `68f59d8` Phase 2, `ed79310` Phase 3, `e558f3a` Phase 4, `4869d6b` Phase 5, `90ed556` Phase 6, `33cd8d3` graphics, `f72c995` GUI, `49d1098` lab phase and `ea9e1f1` Phase 11. | A commit author can submit shared work. Confirm design, implementation and review responsibilities. |
| Muhammad Kaif Bin Abubakr, 502578 | Named in proposal. No separately named Git author in the inspected history. | Confirm paired work, design, testing, demonstration and documentation with examples, notes or other records. |

`git log --format="%h %an %s" ab51a94..HEAD` reproduces the history. `git show --stat HASH` identifies changed files. `git status --short` also showed existing working-tree changes including demo guides and new test scripts. These have no reliable individual attribution from the status listing.

## Proposed balanced presentation responsibilities, pending both students' approval

This table is a suggestion for organizing the viva. It makes no historical claim about who wrote the code.

| Presenter | Proposed technical scope | Practical evidence to prepare |
|---|---|---|
| Saad | Build, ISA, privilege transitions, traps, scheduler and memory | Trace a frame, show the six tasks, explain PMP and accounting limits |
| Kaif | Device queues, storage, desktop, lab models and automated verification | Trace a write and an input event, compare pipeline and cache results |
| Both | Upstream credit, architecture diagram, experimental limits and report review | Confirm actual past work, identify paired tasks and rehearse each other's demonstrations |

Before final submission replace this proposal with a jointly confirmed statement of actual work. Do not infer effort percentages from commit counts.
