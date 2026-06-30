## Compile
```
g++ main.cpp -O2 -o hyperafd
g++ encode_file.cpp -O2 -o encoder
g++ calculate_accuracy.cpp -O2 -o accuracy_calculator
```
## Usage
Refer to configuration.json for usage details 
### AFD Discovery
```
./hyperafd -f configuration.json
```
### Data Encoding
```
./encoder -f configuration.json
``` 
### Accuracy Comparison
```
./accuracy_calculator -f configuration.json
``` 
## Comparison 
We compare **HyperAFD** with the state-of-the-art algorithm pyro [https://doi.org/10.14778/3192965.3192968]

https://github.com/sekruse/pyro/releases

## Experiment setup 
### Null Handling
Our experiments assume distinct NULL markers are semantically different (e.g., "" ≠ "" ≠ ?). In general, NULL = NULL semantics tend to produce more spurious dependencies and increase runtime, as treating all NULL as equal introduces additional tuple-pair agreements that may not reflect the intended data semantics. Pyro treats all NULL as equal by default, and its NULL != NULL configuration appeared non-functional in our environment, so we used the following workaround.

Preprocess the data with $encoder$ before running either Hyper-AFD or Pyro. This maps each distinct missing-value marker to a unique numeric placeholder (e.g., "" → 1, "" → 2, "A" → 3, "A" → 3), aligning Pyro's built-in equality semantics with our assumption.
Note: Running on the original data without this encoding may yield different dependency sets and runtimes from those reported in the paper. However, both algorithms remain correct and comparable under either setting; the encoding is only required to match the exact experimental configuration in the paper.
### Encoder
$encoder$ generates a transformed dataset that is equivalent to the original for AFD discovery, differing only in that identical NULL markers within the same column are replaced by distinct numeric values. This allows Pyro to effectively treat NULL != NULL while using its default configuration.
