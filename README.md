# Distributed MapReduce Word Count

A university project developed as part of the Computer Networks and Distributed Systems course at TU Berlin.

The project implements a distributed word-count system in C using ZeroMQ, POSIX threads and the MapReduce model.

A distributor splits text files into chunks, sends map and reduce requests to multiple workers, and combines the results into a word-frequency list.

## Build

Requires a C compiler, CMake, and ZeroMQ (`libzmq3-dev` on Ubuntu).

```bash
cmake -S . -B build
cmake --build build
```

## Run

Start two workers in separate terminals:

```bash
./build/zmq_worker 5555
./build/zmq_worker 5556
```

Then run the distributor in a third terminal:

```bash
./build/zmq_distributor book_1.txt 5555 5556
```

The program prints the word frequencies in CSV format and shuts down the workers when processing is complete.

## Example Inputs

Two text files are included for testing with larger inputs:

- `book_1.txt` — *Middlemarch* by George Eliot.
- `book_2.txt` — *Frankenstein* by Mary Shelley.


Both texts are sourced from Project Gutenberg. Their original attribution and license notices are retained in the text files.

Originally developed on TU Berlin's GitLab.
