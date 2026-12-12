# My Results — Full Version History

Every score on this page is a real Codeforces score from my own submissions,
unless the note clearly says "local test". I have not added any guessed numbers.

Contest: Codeforces 2291, ICPC 2026 Online Challenge 2, Problem A.
There are 25 tests. Every test gives marks out of 100.
Time limit is 5 seconds per test. Memory limit is 256 MB.

---

## Score Journey

![My score journey from Python to C++](../assets/score_journey.png)

| Version | Language | Codeforces score | What changed |
|---------|----------|-----------------:|--------------|
| v5 | Python | 825.967 | Early Python solver |
| v17 | Python | 830.523 | Beam search start, better repair. My Python best |
| v16 | C++ | 883.807 | Full shift to C++. First big jump |
| v60 | C++ | 885.177 | Better use of the 5 seconds |
| v78 | C++ | 884.541 | Exact branch and bound for small tests |
| v85 | C++ | 888.592 | Strong tabu search with fast scoring |
| v87 | C++ | 888.465 | Small changes. Score almost same |
| v88 | C++ | 888.790 | Memory use came down a lot |
| v88fresh | C++ | 885.349 | Local gains did not come on real tests |
| v89 | C++ | 888.799 | Better starting orders (NEH family) |
| **v90** | **C++** | **889.438** | **My best score. All good parts together** |
| v93 | C++ | 888.053 | New stacked ideas. Score fell a little |
| v96 | C++ | 888.085 | Ported version. Almost same as v93 |
| v100 | C++ | 888.874 | My last submitted version |
| v101 | C++ | not submitted | Safest version. No invalid answer in any test |
| v104wf | C++ | not submitted | One safety fix for loose budget tests |
| v105 | C++ | not submitted | Segment DP became 2 times faster |
| v106 | C++ | not submitted | LKH style k-opt moves added |
| v107 | C++ | not submitted | Better handling of cost, gain and risk test families |
| v108 | C++ | not submitted | Latest version. Small gains in local tests |

One honest note: after v90, my score stayed near 888 to 889.
Many new ideas gave small gains in local tests,
but on real tests the score did not move much.
The top players were near 914. So the gap was about 25 points.
I could see the gap clearly, but closing it needed a new big idea,
not small tuning. That is the truth of this contest for me.

---

## Points on Every Test

![Points on every test, v100 and v90](../assets/per_test_v100.png)

This chart uses the real judge report of v100 (total 888.874)
and v90 (total 889.438). Full judge reports are saved in this folder:

- [protocol_v90.md](protocol_v90.md) — judge report of my best version
- [protocol_v100.md](protocol_v100.md) — judge report of my last version

What the chart tells us:

- 8 tests gave below 30 points. These are the hard, tight tests.
  The weakest test gave only 25.2 points.
- The best tests gave about 47 points.
- v90 and v100 are very close on every test. Difference is below 0.4 points per test.
- Test 20 gave 29.2809 in both versions. That answer was proven best possible.
  No solver can beat it. It only looks low because the test itself is tight.

---

## Time and Memory

- My solver uses about **4.9 seconds** of the 5 second limit.
- Memory use is **less than 40 MB** of the 256 MB limit.
- One early version crossed 256 MB and got zero on some tests.
  That one mistake taught me to check memory in every version.
- On small tests, the solver finishes early.
  Branch and bound proves the best answer, so no need to use full time.

---

## Files for Every Version

- Latest code: [../src/solver.cpp](../src/solver.cpp)
- Neatly formatted code: [../src/solver_formatted.cpp](../src/solver_formatted.cpp)
- Last submitted version: [../versions/v100.cpp](../versions/v100.cpp)
- Safest version: [../versions/v101.cpp](../versions/v101.cpp)
- Day to day experiment notes: [campaign_log.md](campaign_log.md)

---

*By Praveen Kumar Jayswal. All scores are from my own Codeforces submissions.*
