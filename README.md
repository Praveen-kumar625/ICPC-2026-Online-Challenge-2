# Optimal Multi-Agent Collaboration Routing

![C++23](https://img.shields.io/badge/C%2B%2B-23-14213D?style=for-the-badge&logo=cplusplus)
![Codeforces](https://img.shields.io/badge/Codeforces-Contest%202291-0E7C7B?style=for-the-badge)
![ICPC](https://img.shields.io/badge/ICPC-2026%20Online%20Challenge%202-F2A007?style=for-the-badge)
![Best Score](https://img.shields.io/badge/Best%20Score-889.438-14213D?style=for-the-badge)

My solver for **Problem A** of the **ICPC 2026 Online Challenge 2**, hosted on Codeforces as contest 2291.
I started in Python at 830.5 points. I finished with a best score of **889.438** in C++.

![One page summary of the problem and my work](assets/infographic.svg)

---

## The Problem, in Simple Words

We have up to **500 AI agents**. We must fix one order to run them, one after the other.

But there are rules:

- Some agents must come **before** some other agents.
- Every agent has a **place range**. It can sit only inside that range.
- The total **token cost** must stay inside a given **budget**.
- When two good agents sit side by side, we get **bonus marks**.
- When two risky agents sit side by side, we **lose marks**.

So the full game is this: find the one order that gives the most marks, without breaking any rule.

You can read the official problem here:
[Codeforces Contest 2291, Problem A](https://codeforces.com/contest/2291/problem/A)

### How marks are given

Every test gives marks out of 100. There are 25 tests. So the full score is out of 2500.

The formula has three parts:

```
Marks  =  100  x  Quality part  x  Cost part  x  Risk part
```

- **Quality part** — more agent quality and more good neighbours means more marks.
- **Cost part** — if the cost comes close to the budget, marks fall fast.
- **Risk part** — risky neighbours cut the marks, slowly but surely.

One small note: cost and risk do not cut marks in a straight line.
They cut marks like a curve. So the last few rupees of cost hurt the most.
This one idea changed my full approach. I started working in "log space",
where the curve becomes a simple sum. Then every small change became easy to count.

---

## My Approach

![How my solver works, step by step](assets/approach_flow.svg)

My solver works in simple steps:

1. **Read the input.** Agents, rules, place ranges, and the budget.
2. **Make good starting orders.** I use beam search and NEH style rules.
   NEH means: take agents one by one and put each agent at its best place.
   I make many starting orders, not just one. Different orders, different luck.
3. **Improve the order.** This is the main part.
   - **Tabu search** — try small changes, like moving one agent to a new place.
     If a change gives more marks, keep it. A small memory list stops us
     from going round and round in circles.
   - **ALNS** — remove a group of agents and put them back in a smarter way.
     The solver learns which removal style works best and uses it more.
4. **Polish small windows.** Take a small part of the order, say 18 agents.
   Find the truly best arrangement of that part with exact segment DP.
   Small part, perfect answer. Do this again and again on different parts.
5. **Small N? Prove the best.** When the number of agents is small,
   branch and bound can prove the best possible answer. No guessing needed.
6. **Best answer out.** Time limit is only 5 seconds.
   So the solver keeps checking the clock, and the best order found so far
   is always saved and ready.

One more smart trick: **fast scoring**.
When we move one agent, we do not count the full score again.
We count only the small change. This makes the search very fast.
In 5 seconds, the solver can try lakhs of changes.

Full detail is in [docs/APPROACH.md](docs/APPROACH.md).

---

## My Results

![My score journey from Python to C++](assets/score_journey.svg)

| Version | Language | Score | Small note |
|---------|----------|------:|------------|
| v17 | Python | 830.523 | My Python best |
| v16 | C++ | 883.807 | First big jump after shifting to C++ |
| v60 | C++ | 885.177 | Better time use |
| v78 | C++ | 884.541 | Exact branch and bound added |
| v85 | C++ | 888.592 | Strong tabu search |
| v87 | C++ | 888.465 | Small changes, almost same |
| v88 | C++ | 888.790 | Memory use came down a lot |
| v89 | C++ | 888.799 | Better starting orders |
| **v90** | **C++** | **889.438** | **My best score** |
| v93 | C++ | 888.053 | New ideas, but score fell a little |
| v96 | C++ | 888.085 | Ported version, almost same |
| v100 | C++ | 888.874 | My last submitted version |
| v108 | C++ | — | Ready, but not submitted yet |

![Points on every test, v100 and v90](assets/per_test_v100.svg)

The red bars are the hard tests. On these tests, even good solvers get below 30 points.
My best version and my last version are very close on every test.
The gap is small, but at the top level, small gaps decide the rank.

Full version history is in [docs/RESULTS.md](docs/RESULTS.md).

---

## What I Learnt

1. **5 seconds is very small.** A fast method beats a perfect slow method.
   My best ideas were useless if they needed 30 seconds.
2. **Memory also matters.** One version crossed the 256 MB memory limit
   and got zero on some tests. After that, I checked memory in every version.
   My final solver uses less than 40 MB.
3. **My own test data can fool me.** I made my own tests for tuning.
   Sometimes a change looked great on my tests but did nothing on real tests.
   Real tests are always a little different.
4. **Language speed is real.** Shifting from Python to C++ gave me about 53 points.
   Same ideas, faster language, much better score.
5. **Not every famous method works.** I tried simulated annealing, ant colony,
   genetic methods and many more. Most of them lost to my simple tabu search.
   The right method for the problem matters more than a famous name.
6. **Keep the best version safe.** In this contest, the last submission counts
   for final testing. So the best version must go last. Always.

---

## How to Run

You need a C++ compiler with C++23 support. Then:

```bash
g++ -O2 -std=c++23 -o solver src/solver.cpp
./solver < input.txt
```

- **Input:** one test case, in the format given in the official problem.
- **Output:** one line with the agent order, like `3 1 4 2 5 ...`.
- The solver uses about 4.9 seconds and less than 40 MB memory.

If you only want to read the code, open
[src/solver_formatted.cpp](src/solver_formatted.cpp).
It is the same code, formatted neatly with proper spacing.

---

## Folder Structure

```
icpc2291-repo/
├── README.md                  <- you are here
├── assets/                    <- all images and graphs
│   ├── infographic.svg
│   ├── approach_flow.svg
│   ├── score_journey.svg
│   └── per_test_v100.svg
├── src/
│   ├── solver.cpp             <- latest solver (v108 line)
│   └── solver_formatted.cpp   <- same code, neatly formatted
├── submit/
│   └── solver_submit.txt      <- Codeforces submit file (size limit safe)
├── versions/
│   ├── v100.cpp               <- last submitted version, 888.874
│   ├── v100_formatted.cpp     <- same code, neatly formatted
│   └── v101.cpp               <- safest version for validity
└── docs/
    ├── APPROACH.md            <- my approach in full detail
    ├── RESULTS.md             <- full version history with scores
    ├── campaign_log.md        <- my day to day experiment notes
    ├── protocol_v90.md        <- judge report of my best version
    ├── protocol_v100.md       <- judge report of my last version
    └── v104wf_report.md ...   <- reports of later versions
```

---

## One Honest Note

This contest is still running. It ends on **22 December 2026**.
I am sharing this code for learning, so that other students can see
how a big optimisation problem is attacked step by step.
Please do not copy this code for your own submission in the live contest.
That will be against the contest spirit, and it can get you disqualified.

---

## Author

**Praveen Kumar Jayswal**
B.Tech CSE, 2028 batch
Codeforces: [Praveen_4446](https://codeforces.com/profile/Praveen_4446)
