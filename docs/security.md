# Kogatana - Security notes

## Security notes

- Bound input lengths.
- Do not `eval` results inside Kogatana.
- Treat prompt strings as data (no format-string footguns).
- Careful with password-like input if added later (no echo, wipe buffers).
