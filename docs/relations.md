# Kogatana - Relations

## Place in the stack

```text
shell scripts / CI / human at prompt
              │
          Kogatana   ← you are here  (cmd/)
           ╱  │  ╲
      Toi? Chakai Irodori
              │
            Kuchi
```

| May depend on | Must not |
|---------------|----------|
| **Kuchi**, **Irodori**; thin **Chakai** / **Toi** when interactive | Reimplement a parallel tea runtime forever; keep half-open ttys |

---

## Relation to other packages

| Package | Relationship |
|---------|----------------|
| **Kuchi** | Tty open/restore |
| **Irodori** | Styling |
| **Chakai / Toi / Ishidatami** | Interactive guts when not hand-rolled |
| **Enpei** | Different product (persistent SSH host) |
| **WinTune / apps** | May call Kogatana from scripts; not required |
