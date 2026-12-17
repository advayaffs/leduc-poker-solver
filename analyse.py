"""Turns results/*.csv into the README tables and charts."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

c = pd.read_csv("results/convergence.csv")
c["family"] = c.method.str.replace(r" \d+$", "", regex=True)
fig, ax = plt.subplots(figsize=(8, 4.5), dpi=160)
colours = {"CFR": "#8a949e", "CFR+": "#1f5fa8", "DCFR": "#2f8f5b", "Sampled CFR": "#b5432a"}
for name, g in c.groupby("family"):
    m = g.groupby("iterations")[["visits", "exploitability"]].mean()
    ax.loglog(m.visits, m.exploitability, color=colours[name], lw=2.2, label=name)
ax.set(xlabel="Work done (decision points visited)", ylabel="Exploitability (chips per hand)", title="Newer update rules need far less work than plain CFR")
ax.legend(frameon=False)
ax.spines[["top", "right"]].set_visible(False)
fig.tight_layout(); fig.savefig("convergence.png")
print(c.groupby(["family", "iterations"])[["visits", "exploitability"]].mean().to_string())

f = pd.read_csv("results/frontier.csv")
print("\n" + f[f.trust.isin([0, .25, .5, .7, .9, 1])].pivot(index="trust", columns="opponent", values=["winnings", "exploitability"]).round(3).to_string())

d = pd.read_csv("results/learning.csv")
g = d.groupby(["opponent", "trust", "hands"])
print("\n" + g.winnings.agg(["mean", "sem"]).unstack("trust").round(3).to_string())
print("\nexploitability\n" + g.exploitability.mean().unstack("trust").round(3).to_string())
fig, axes = plt.subplots(1, 3, figsize=(11, 4), dpi=150)
for ax, (name, x) in zip(axes, d[d.hands > 0].groupby("opponent")):
    for p, colour in ((.5, "#8a949e"), (.75, "#1f5fa8"), (1., "#b5432a")):
        m = x[x.trust == p].groupby("hands").winnings.mean()
        ax.semilogx(m.index, m, color=colour, lw=2.2, label={.5: "half trust", .75: "75% trust", 1.: "full trust"}[p])
    base = f[(f.opponent == name) & (f.trust == 0)].winnings.iloc[0]
    ax.axhline(base, color="#222222", lw=1, ls=":", label="equilibrium")
    ax.set(title="Opponent " + name, xlabel="Hands observed"); ax.spines[["top", "right"]].set_visible(False)
axes[0].set_ylabel("Chips won per hand"); axes[0].legend(frameon=False, fontsize=9)
fig.tight_layout(); fig.savefig("learning.png")
