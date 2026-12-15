set -eu
cd "$(dirname "$0")"
python3 gen.py
python3 sharp.py
python3 parallel.py
python3 pm4.py
${CXX:-g++} -std=c++20 -O3 -pthread -UNDEBUG -include cstddef -I../../gpu/shadps4 pm4.cpp tree0.cpp -o bench
./bench | tee raw.csv
python3 report.py
