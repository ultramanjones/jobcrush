# Starship of Chameleons Protocol

A starship is a team of AI agents led by a Captain. The Owner gives the Captain orders. The Captain proposes a crew and a plan. The Owner says "engage." The Captain runs the work and sends reports.

This folder is the protocol. It is rules and files. It is not a program.

Status, November 29, 2026: written, not yet run. The first ship is the test.

## What is here

| File | What it is |
|---|---|
| `PROTOCOL.md` | The rules every ship follows. Names no AI product. |
| `translators/claude.md` | How to carry out the rules with Claude. |
| `MODEL_GUIDE.md` | Current models, prices, effort levels, and usage numbers. The Captain reads it when choosing the crew. |
| `ship-template/` | An empty ship. Copy it to start a new one. |

The white paper, version 2.0.0, is in `../docs/`. It is the reference. The old Python code in `../src/` is not used by the protocol.

## How to start a ship

1. Copy `ship-template/` to `../ships/<ship-name>/`.
2. Fill in `ORDERS.md` in the copy.
3. Open Claude Code in the copy's folder and type: `Read CAPTAIN.md and act as Captain.`
4. The Captain presents the crew sheet and the plan, then waits.
5. Change anything you want. When it is right, say `engage`.

## Owner commands

`engage`, `status`, `pause`, `resume`, `stand down`
