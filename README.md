# Simple Clinic Registration & Waiting Room System

A command-line C program for clinic check-in, triage ordering, and patient record persistence.

## Features
- Register patients with a triage priority (`1` = Emergency, `2` = Urgent, `3` = Routine).
- Call the next patient and mark them as served.
- Sort the active waiting line by priority (tie-broken by arrival order).
- Save and reload patient records via `patients.csv`, rebuilding the unserved waiting queue in FIFO order.
- Built-in assertions via `--test`.

## Data Structures & Concepts
- **Linked List (`Patient`):** Dynamically stores every registered patient record across the session.
- **Queue (`WaitingQueue`):** Circular-array FIFO queue managing active patients waiting to be called.
- **Sorting (`sort_queue_by_priority`):** Insertion sort on a snapshot of the queue ordered by `priority`, then `arrival_order`.

## Build & Run

```bash
gcc -Wall -Wextra -std=c11 clinic_queue.c -o clinic_queue
./clinic_queue --test
./clinic_queue