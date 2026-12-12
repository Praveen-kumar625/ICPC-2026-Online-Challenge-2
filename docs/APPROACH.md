# My Approach in Full Detail

This page explains how my solver works, step by step, in simple words.
The problem is Codeforces contest 2291, Problem A:
[Optimal Multi-Agent Collaboration Routing](https://codeforces.com/contest/2291/problem/A).

---

## 1. First, Understand the Problem

We have up to 500 AI agents. We must fix one order to run them.

Rules we cannot break:

- **Before-after rules.** Some agents must come before some other agents.
  There can be up to 5000 such rules.
- **Place range.** Every agent can sit only inside its own place range.
  For example, agent 7 can sit only between place 100 and place 200.
- **Budget.** The total token cost must stay inside the given budget.

Marks come from three parts:

```
Marks  =  100  x  Quality part  x  Cost part  x  Risk part
```

- Quality part grows with agent quality and good neighbours.
- Cost part falls when cost comes close to the budget.
- Risk part falls when risky agents sit side by side.

### The one idea that helped me most

Cost and risk cut marks like a curve, not in a straight line.
So I changed the full problem into **log space**.
In log space, the curve becomes a simple sum:

```
Value  =  log(Quality)  -  Cost / Budget  -  0.002 x Risk
```

Now every small change in the order gives a small, clear change in value.
I can count it fast. I can compare two orders easily.
Almost everything in my solver works on this one value.

### Why is this problem hard?

- 500 agents means the number of possible orders is beyond imagination.
  We can never try all orders.
- The rules fight with each other. A cheap order may break the place range.
  A good-neighbour order may cross the budget.
- Time limit is only 5 seconds per test. Memory limit is 256 MB.
- Tests are of different types. Some tests are tight on cost.
  Some tests care more about good neighbours. Some care more about risk.
  One fixed setting does not fit all tests.

So the plan was clear: make a good order fast, then keep improving it
till time is almost over. Always keep the best order safe.

---

## 2. Step One — Make Good Starting Orders

A bad start wastes the full 5 seconds. So I make many starting orders:

- **Beam search.** Build the order place by place.
  At every place, keep only the best few half-orders.
  Drop the weak ones early. This gives a strong start.
- **NEH construction.** Take agents one by one.
  Put every new agent at the place where it fits best.
  Simple idea, very good results.
- **Rule based orders.** Some simple rules also work well.
  For example, put cheap agents early to save cost.
  I keep a full family of such rules and try them all.

Then I quickly score all starting orders and keep the best few for the next step.

---

## 3. Step Two — Improve the Order

This step uses most of the 5 seconds. Three methods work together:

### Tabu search

- Try small changes: move one agent to a new place, swap two agents,
  or shift a small group.
- If a change gives more marks, keep it.
- Keep a small memory list of recent changes.
  Do not undo them at once. This stops the search from going in circles.
- Sometimes accept a slightly worse order. This helps to escape
  from a local best place and find a better area.

### ALNS — destroy and repair

- Remove a group of agents from the order. This is the "destroy" part.
- Put them back one by one at their best places. This is the "repair" part.
- The solver keeps a score for every destroy style.
  Styles that give good results get used more. The solver learns while it runs.

### LKH style k-opt moves

- This idea comes from the famous travelling salesman problem.
- It changes a few neighbour links at one time, in a smart way.
- It is very good for making good neighbours sit together.

### Fast scoring — the secret of speed

When we move one agent, we do **not** count the full score again.
We count only the small change near the moved agent.
This is called delta scoring. It makes every try very cheap.
Because of this, the solver can try lakhs of changes in 5 seconds.

All numbers are stored as whole numbers (scaled by 1000).
So there is no floating point mistake in the counting.
Only the log part uses decimal numbers.

---

## 4. Step Three — Polish Small Windows

Take a small part of the order, say 18 agents in a row.
Now find the **truly best** arrangement of only these 18 agents,
keeping all rules safe. This is done with exact segment DP.

- Small part, perfect answer. No guessing.
- Then move the window to another part and polish again.
- Do this again and again, all over the order.

This step gave me clean, steady gains in almost every version.
It is slow for big windows, so the window size is kept small and safe.
One lesson here: my DP tables were once sized for window 20,
but I never used more than 18. That extra size ate a lot of memory.
Fixing it brought memory use down from about 118 MB to about 34 MB.

---

## 5. Step Four — Small N, Prove the Best

When the number of agents is small, we do not need to guess.
**Branch and bound** can search smartly and prove the best possible answer.

- It builds the order step by step.
- At every step, it counts an upper limit of marks still possible.
- If that limit is already below our best answer, it stops that branch.
  No need to waste time there.
- For very small N (16 or less), I use exact Pareto DP instead.

On small tests, my solver often finishes early with a proven best answer.
That is why some tests in my judge report show less time used.
The solver was not slow. It was already sure.

---

## 6. What Worked Well

- **Shifting from Python to C++.** About 53 points gained. Same ideas, faster language.
- **Log space value.** Made every comparison simple and fast.
- **Delta scoring.** Lakhs of tries inside 5 seconds.
- **Tabu search + ALNS + segment DP together.** Each method covers
  the weak point of the other. Together they are strong.
- **Many starting orders.** Different starts reach different good areas.
- **Branch and bound for small N.** Full marks on small tests, with proof.
- **Checking the clock again and again.** The best order is always saved.
  Time over never means answer lost.

## 7. What Did Not Work

I tried many famous methods. Most of them lost. Honest list:

- **Pure simulated annealing** — about 6 points behind my tabu search.
- **Ant colony optimisation** — too slow to learn in 5 seconds.
- **Genetic methods and BRKGA** — good orders got broken in mixing.
- **Particle swarm, scatter search, MCTS** — no real gain on this problem.
- **Shifting bottleneck, ATC rules, breakout local search** — all below my base.
- **More time alone** — giving my solver full time changed almost nothing.
  The search quality was the limit, not the clock.
- **Tuning on my own tests** — sometimes it looked great at home
  and did nothing on real tests. My test data was not fully like real data.

This taught me one big lesson: **the right method for the problem
beats a famous method name, every time.**

---

## 8. The Final Pipeline

```
Read input
   |
Make many starting orders   (beam search + NEH + simple rules)
   |
Improve the order           (tabu search + ALNS + k-opt moves)
   |        ^
Polish small windows        (exact segment DP)   ---- repeat till time is almost over
   |
Small N? Prove the best     (branch and bound / exact DP)
   |
Print the best order found
```

- Time used: about 4.9 seconds out of 5.
- Memory used: less than 40 MB out of 256 MB.
- Best score: **889.438** (version v90).
- Last submitted: **888.874** (version v100).
- Latest version v108 is ready, with small extra gains in local tests.

---

*By Praveen Kumar Jayswal. Shared for learning.*
*The contest runs till 22 December 2026. Please do not copy this code
for a live contest submission.*
