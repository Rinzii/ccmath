# Proof templates

`generate.py` fills in a trusted Lean (`.lean.in`) or Gappa (`.g.in`) template and runs the corresponding prover. It writes the output only if the prover accepts that instance. Use `.lean` for Lean source, `.g` for a Gappa goal or `.v` for a Gappa certificate.

Write the proof in its native syntax. Use `@name@` in place of a whole numeric operand and pass `name=literal` once per distinct slot. For example, `base=81 numerator=3` turns `@base@ ^ @numerator@` into `81 ^ 3`. A slot can repeat, but `2@base@` is invalid. Comments and quoted Lean text stay unchanged.

From the repository root with `lean` on `PATH`:

```sh
python3 tools/proofs/generate.py tools/proofs/templates/DyadicPower.lean.in Witness.lean \
  base=81 numerator=3 shift=2 result=27
```
