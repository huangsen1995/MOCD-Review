# Third-party components

|Component|Source and role|License or notices|
|---|---|---|
|CFaults|[pmorvalho/CFaults at fa3b2c8](https://github.com/pmorvalho/CFaults/tree/fa3b2c87312a2735095f6b2345462fecd3e97079). Four Python modules used for CFaults and its BugAssist and SNIPER reproductions.|[MIT](Baselines/CFaults/LICENSE)|
|mbd-mobs|[alexeyignatiev/mbd-mobs at 20aee8d](https://github.com/alexeyignatiev/mbd-mobs/tree/20aee8de147387f61d48777c3949e2ab00aa954e). DC, HSD and required C++ dependencies.|[MIT](Baselines/mbd-mobs/LICENSE), [Glucose and MiniSat notices](Baselines/mbd-mobs/src/hsd/deps/hitman/sat/glucose30i/core/solver.cc)|
|libclang 18.1.1|[Windows wheel and digest](MOCD/ThirdParty/libclang/Source.txt)|[LLVM notices](MOCD/ThirdParty/libclang/LICENSE.TXT)|
|Z3 4.13.4|[Windows wheel and digest](MOCD/ThirdParty/z3-solver/Source.txt)|[MIT](MOCD/ThirdParty/z3-solver/LICENSE.txt)|
|WebView2 SDK|[Header and static loader](MOCD/Studio/WebView2)|[License](MOCD/Studio/WebView2/LICENSE.txt) and [notices](MOCD/Studio/WebView2/NOTICE.txt)|

The Linux package uses libclang 18.1.1 and Z3 4.13.4 from the [pinned Linux wheels](Linux/native.py) under the same LLVM and Z3 notices linked above. It links to the system zlib. Chrome and Playwright are used only in the Linux workflow for UI testing.

The [source manifest](Baselines/sources.json) records the upstream archive locations and SHA-256 digest of each imported baseline file. Only files needed by the experiment and the corresponding notices are included. The Windows compatibility headers are in [Experiments/win](Experiments/win). Python packages are installed separately from [the version lock](Experiments/requirements.txt).
