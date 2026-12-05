# Budget-selection pilot (DECISIONS D-04)

The budget decision was made on 2026-12-04 with a scratch harness. That harness computed **only** clean-channel training accuracy for within-group pairs. These CSVs re-run the same eight configurations through the committed CLI, and the `train_within` values match the harness to every printed digit.

The CLI also writes held-out columns. They were produced after the decision, were **not** consulted for it, and must not be used to argue for the budget.

Reproduce one file:

```bash
./koinesis --topology restricted --train-noise 0 --seed 9001 --generations 20000 --games 64 --log-every 5000 --quiet --detail results/pilot/pilot_restricted_g64_s9001.csv
```

Final clean `train_within`:

| topology | games/role | seed 9001 | seed 9002 | gate ≥ 0.80 on both |
|---|---|---|---|---|
| restricted | 32 | 0.835 | 0.806 | yes |
| mixed | 32 | 0.699 | 0.728 | **no** |
| restricted | 64 | 0.874 | 0.939 | yes |
| mixed | 64 | 0.822 | 0.895 | yes |
