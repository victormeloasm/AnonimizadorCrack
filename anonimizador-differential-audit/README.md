# Anonimizador — synthetic differential audit

This harness checks privacy policy and transformation invariants using only an in-memory, generated test fixture and two public, fixed test keys. No production database, real input list or secret key is used. The generated CPF-shaped numbers are test inputs; their check digits are valid, but registration status is not checked and they must not be used externally.

## Build and run

Requires a C++23 compiler and the .NET SDK needed to build the checked-out Anonimizador source (its global.json requests .NET 10; its library and this probe target net8.0). Place this directory alongside the extracted `Anonimizador-main` directory, or supply the absolute project path.

```sh
make
dotnet build Probe/Probe.csproj -c Release -p:AnonimizadorProject="$(realpath ../Anonimizador-main/src/Anonimizador/Anonimizador.csproj)"
set -o pipefail
dotnet Probe/bin/Release/net8.0/Probe.dll | ./audit
```

Override the compiler if needed: `make CXX=g++`.

## What is measured

- Same fixture value in different column-name classifications under Pass and Block.
- Valid output check digits, no collisions on the distinct synthetic inputs, repeatability and normalization across CPF masks.
- 1,024 pairs differing in just one of the nine base digits. Output Hamming distance counts only these nine digits, not the dependent check digits.
- Descriptive observations of fixed points and equal outputs under the two test keys. Neither is automatically a failure of a finite-domain permutation.

The C# probe emits only generated fixture data and categorical policy outcomes; the C++ tool validates the fixture transcript and computes the report. The tool does not reverse pseudonyms, search for keys, or connect to a database.

Exit 0 = checked policy and invariants pass; 1 = one or more failures; 2 = bad/incomplete fixture. A passing run does not imply a cryptographic security proof. The random-digit mean of 8.1 is only a heuristic comparison, not a pass/fail threshold.

The policy expectation is that known personal values must never pass through unchanged merely because their column names resemble IDs. A true internal numeric identifier is the control. The generic observation field is deliberately non-sensitive; its Pass behavior is not treated as a violation.

The C++ evaluator has been compiled and exercised with generated mock transcripts. The .NET integration requires local validation: the SDK is not installed in the development environment.
