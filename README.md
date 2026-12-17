# Leduc poker: how far should you trust an opponent model?

**Question.** Equilibrium poker is safe, but it wins little from weak players. A best response to an opponent wins the most, but only if your model of him is right. How much should you trust a model built from limited data?

**Answer.** It depends on the opponent's mistake.

- **Against a player who calls too much,** trusting the model 75% beat trusting it fully until somewhere between 3,000 and 10,000 observed hands. After 30 hands, full trust did no better than ignoring the model.
- **Against players who fold or bluff too much,** full trust won more even after 30 hands.
- **Full trust is always dangerous.** It can lose about 3 chips a hand to a player who adapts. At 75% trust, that risk was 0.1 to 1.1 chips.

![Winnings against hands observed](learning.png)

Leduc is a small poker game with six cards and two betting rounds. It has a standard 288 decision points when suits are ignored.

## Results

**The solver is right.** The first player's value comes out at -0.085606 chips per hand, matching the published -0.0856. A perfect opponent could win only 0.000003 chips a hand from the final strategy.

**Newer update rules need far less work.** Exploitability after the same number of passes:

| Passes | CFR | CFR+ | DCFR |
|---:|---:|---:|---:|
| 64 | 0.1554 | 0.0228 | 0.0169 |
| 1,024 | 0.0123 | 0.00026 | 0.00015 |
| 16,384 | 0.00127 | 0.000004 | 0.000003 |

Sampling one deal at a time was much less efficient here: 0.005 after 96 million decision points, against 0.000004 after 9 million for CFR+. Sampling is meant for games too large to walk in full, and this one is small.

![Convergence](convergence.png)

**With a perfect model, a little caution is cheap.** Against the calling player, 70% trust kept 86% of the winnings with 14% of the exposure.

| Trust | Winnings (chips/hand) | Exploitability |
|---:|---:|---:|
| 0% (equilibrium) | 0.236 | 0.000 |
| 50% | 0.765 | 0.159 |
| 70% | 0.883 | 0.325 |
| 100% | 1.025 | 2.283 |

**With a learned model, winnings against the calling player** (average of 200 repeats, standard errors up to 0.012):

| Hands observed | 50% trust | 75% trust | 100% trust |
|---:|---:|---:|---:|
| 30 | 0.453 | **0.534** | 0.233 |
| 300 | 0.616 | **0.729** | 0.502 |
| 3,000 | 0.740 | **0.846** | 0.803 |
| 10,000 | 0.759 | 0.878 | **0.902** |

## Method

- **Solving:** counterfactual regret minimisation with four update rules: plain CFR, CFR+ (Tammelin, 2014), discounted CFR (Brown and Sandholm, 2019) and external sampling (Lanctot et al., 2009). Each walk of the public tree handles all private cards at once.
- **Partial trust:** the restricted Nash response of Johanson, Zinkevich and Bowling (2007). The opponent follows the model with probability p and otherwise plays his best.
- **Opponents:** equilibrium with one habit added. The caller turns 70% of his folds into calls, the folder turns 30% of his calls into folds, and the bluffer turns 30% of his checks into bets.
- **Learning:** watch N hands with all cards shown, starting from equilibrium counted as five imaginary observations per decision.

## Run

```bash
make test       # under a minute
make results    # about two minutes; needs pandas and matplotlib
```

The tests compare the fast evaluation with a slow card-by-card one. They also check that the game is zero-sum, that best responses earn what they claim, and that no random strategy beats them.

## Limitations

- The opponents never adapt, and each has one exaggerated habit.
- All cards are shown after every hand. Real players hide losing cards, which makes learning slower.
- The 75% figure was picked from four trust levels, not optimised. It is not a universal rule.
- Leduc is tiny. Full poker needs sampling and grouping of similar hands.
