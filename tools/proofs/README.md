# Proof templates

If you'd like to check the same proof with different constants, you can use a Lean (.lean.in) or Gappa (.g.in) template.
Please only use templates you trust.

For each constant you'd like to change, replace the entire operand with @name@.
Pass name=literal to [generate.py](generate.py) once per name, even if it appears several times in the template.

For example, passing base=81 and numerator=3 replaces @base@ ^ @numerator@ with 81 ^ 3.
The script leaves comments and quoted Lean text unchanged.

To try the [dyadic power example](templates/DyadicPower.lean.in), make sure lean is on your PATH and run this command from the repository root.

```sh
python3 tools/proofs/generate.py tools/proofs/templates/DyadicPower.lean.in Witness.lean \
  base=81 numerator=3 shift=2 result=27
```

The script runs the prover and writes Witness.lean only if Lean accepts the proof.
If you're using Gappa, choose .g for the goal or .v for the certificate.
