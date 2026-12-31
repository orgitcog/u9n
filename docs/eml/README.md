# EukaryoticML (EML) specification contract

Machine-readable contract for EukaryoticML: a mapping of eukaryotic cell architecture (nucleus,
mitochondria, ER, Golgi, ribosomes, lysosomes, cytoskeleton, plasma membrane) onto computational
paradigms, with enzyme kinetics, signalling pathways, stress responses, homeostatic set-points,
inter-organelle protocols, lifecycle events and a cell-cycle-based versioning scheme. It is the
formal counterpart of the `cosys-cell` mapping described in
`../cosysoc/COSMOS_SYSTEM_RN_PK_COMPLETE_ANALYSIS.md` (section 9.4).

The contract is `contract_only`: it runs no binaries and describes no training run.

## Files

| File | Purpose |
|------|---------|
| `eml-spec-1.0.0.json` | The contract as originally authored. Validates with 3 errors and 21 warnings (see report). |
| `eml-spec-1.0.1.json` | PATCH release: the same contract with 24 consistency fixes, a `changelog` block and a new hash. Validates clean. |
| `VALIDATION_REPORT-1.0.0.md`, `VALIDATION_REPORT-1.0.1.md` | Output of the validator for each version. |
| `validate_eml.py` | Validator (standard library only). |
| `make_101.py` | The exact transform that produced 1.0.1 from 1.0.0. |

## Validating

```sh
python3 -I validate_eml.py eml-spec-1.0.1.json VALIDATION_REPORT-1.0.1.md
```

The validator checks: declared counts against list lengths; version fields; parameter values,
alarm and pathology thresholds against ranges; sub-compartment counts against parameters;
API enumerations against pathway ids; lifecycle hooks and protocol steps against API methods;
protocol participants against declared organelles and compartments; agreement of the same
quantity across sections (copy numbers, resting concentrations, ratios); molecular weights
against formulas; and the manifest hash.

## Manifest hash

`manifest_hash` is the SHA-256 of the canonical JSON of the document with the `manifest_hash`
field removed: keys sorted, separators `,` and `:` with no whitespace, UTF-8 without ASCII
escaping. Both 1.0.0 and 1.0.1 reproduce under this recipe.

## 1.0.1 changes

Every edit is listed in `changelog[0].changes` inside `eml-spec-1.0.1.json`. The headline items:

- The stress pathways use the `stress_type` vocabulary of `trigger_stress_response`.
- `vesicle_trafficking` is 5–30 minutes, as its own basis text and the Golgi latencies say.
- One value per quantity where two sections disagreed (ribosome and pore counts, OXPHOS
  complex copies, resting cAMP, IP3 and ER calcium, ATP/ADP ratio).
- The ER organelle id is `er`, matching every other section; `cytoplasm` is declared under
  `shared_compartments`; `nucleus.unrepaired_dsb_count` backs the DNA-damage trigger.
- Latencies for `translate_mrna` and `trigger_upr` follow their basis text.
