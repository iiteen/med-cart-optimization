# Medicine Cart Optimizer

C++17 tool for finding low-cost medicine carts across online stores.

## How to Run (preferred in codespaces)

Create a Codespace from this repository. The dev container provides the C++ toolchain.
Give your desired input in examples/medicine_cart_input.json. other example file is just for guideline about how to fill this input file.

Run the default input:

```bash
bash scripts/run_medicine_cart.sh
```

Run a different input:

```bash
bash scripts/run_medicine_cart.sh examples/my_input.json
```
 
It saves the report to `medicine_cart_output.txt`.
This method works when you either make changes to input files or source code.

## Manual build and test (Linux / Codespaces)

Run these commands from the repository root:

```bash
mkdir -p build
g++ -std=c++17 -O2 src/medicine_cart.cpp -o build/medicine_cart
g++ -std=c++17 -O2 tests/medicine_cart_test.cpp -o build/medicine_cart_test
```

Run the app with an input file:

```bash
./build/medicine_cart examples/medicine_cart_input.json
```

Run the test suite:

```bash
./build/medicine_cart_test ./build/medicine_cart
```
