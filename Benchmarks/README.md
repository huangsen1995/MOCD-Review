# Program corpus

The numeric prefix identifies a pair in [Programs](Programs) and [Tests](Tests). Files are UTF-8. The 44 base functions each have five single-statement fault variants. A test line lists the inputs and expected output. The runner parses these files and simulates the lowered program without compiling student input.

[Answer key](GroundTruth/参考答案.csv) records the injected line and repair. [Original checks](GroundTruth/核验结果.csv) summarize expected test and diagnosis counts. [reference.json](GroundTruth/reference.json) contains the WCNF digest and expected component sets for each method, plus CLI metadata. A diagnosis may contain several components. Agreement on a set of sets is distinct from uniquely identifying the injected fault.

The [exporter](../Experiments/export.cpp) emits the uncompressed gate model. [prepare.py](../Experiments/prepare.py) flips the fault-variable polarity for the soft healthy unit clauses and appends each failed observation. The generated files live in .work/cases.
