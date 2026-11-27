# Playtests, Bug-Reports und automatische Tests

Wie bei Siedler 4 PPC drei Ebenen:

| Ebene | Wer | Wo | Wofür |
|---|---|---|---|
| **Playtest** | du, von Hand | QEMU-VM (Mac OS 9.2.2, G3) oder PowerBook | Spielt es sich wie das Original? |
| **Regression** | Claude, automatisch | Linux-Host-Build | Bleibt alles, was schon ging, gleich? |
| **Abnahme** | Claude, automatisch | PowerBook G3 (`mac-hw-test`) | Ein Feature gilt erst als fertig, wenn es dort wie das Original läuft |

Bugs aus Playtests: GitHub-Issue mit den Labels `playtest` + `bug`
(Vorlage `.github/ISSUE_TEMPLATE/playtest-bug.yml`), sobald das Repository
auf GitHub liegt. Jeder Bug wird zu einem automatischen Test.

Die Werkzeuge (`tools/playtest.sh`, `tools/regress.sh`) kommen aus Siedler 4
PPC, sobald es einen ersten Build gibt (Phase 1).

## Playtest-Prüfliste

Was beim nächsten Anspielen geprüft werden soll. Pro Änderung ein Punkt
(prüfbar, mit Commit oder „noch nicht committet“). Abhaken, wenn es in der
VM oder auf dem PowerBook wie erwartet war; sonst Issue.

Angelegt 2026-11-27. Noch nichts zum Anspielen: Phase 0 (Analyse und
Werkzeuge) hat keinen Build. Der erste Punkt kommt mit Phase 1
(Testbild auf dem PowerBook).
