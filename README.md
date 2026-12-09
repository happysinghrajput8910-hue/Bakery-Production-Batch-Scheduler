# Bakery Production Batch Scheduler

CAP455 – Object Oriented Programming using C++ · MCA · Lovely Professional University · Session 2026-27
**Student:** Brahmanand Singh · **Roll No.:** RD1P2635A22
**Repository:** https://github.com/happysinghrajput8910-hue/Bakery-Production-Batch-Scheduler

A menu-driven C++ console application that manages bakery production batches
(ID, batch name, item, quantity, shift, unit price, Regular/Premium type).
The project was built in four phases (CA1 to CA4); this repository holds the final CA4 version.

## Repository layout

```
/docs    CA4 project report (PDF), git notes
/src     main.cpp  (the whole application, single file)
/data    sample_batches.csv, sample_batch.dat (CA4 format), ca2_sample_batch.dat, ca3_sample_batch.dat
/tests   run_tests.py (61 scripted test cases), TEST_RESULTS.txt (captured output)
README.md
```

## Build and run

Any standard C++11 compiler works (tested with g++ 13, `-std=c++11/14/17`, zero warnings).

```
g++ -std=c++11 -Wall -Wextra src/main.cpp -o scheduler
./scheduler            # Linux / macOS
.\scheduler.exe        # Windows PowerShell
```

The program creates `batch.dat` in the current folder on the first save.
To try the sample data: copy `data/sample_batch.dat` to the working folder and rename it `batch.dat`,
or choose menu **12** and import `data/sample_batches.csv`.

Run the tests (needs Python 3 and g++): `python3 tests/run_tests.py`

## Menu (CA4)

| # | Option | Notes |
|---|--------|-------|
| 1 | Add Batch | validated, duplicate ID rejected |
| 2 | Display All Batches | table with estimated value |
| 3 | Search Batch | by ID, name keyword or item keyword (`find_if`) |
| 4 | Update Batch | confirmation, ID locked, old record kept on error |
| 5 | Delete Batch | confirmation Y/N |
| 6 | Sort and Display | ID, quantity, value, name (`std::sort`) |
| 7 | Statistics Report | `count_if`, `accumulate`, `min_element`, live object count |
| 8 | Undo Last Change | up to 20 changes (undo stack) |
| 9 / 10 | Backup / Restore | `batch.bak` |
| 11 / 12 | Export / Import CSV | quoted fields supported, bad rows skipped with a message |
| 13 | Activity Log | `std::list`, also appended to `activity.log` |
| 0 | Exit | |

## Features by phase

| Phase | Added |
|-------|-------|
| CA1 | `Batch` class, static/inline/friend, array of objects, pointers, `this`, `std::string`, in-memory create/read, duplicate check |
| CA2 | default/parameterised/copy constructors, destructor, binary `batch.dat` (fixed-size records), search with `seekg`, update with `seekp` |
| CA3 | `Batch` + `RegularBatch` + `PremiumBatch`, virtual functions and destructor, `<<`, `>>`, `==`, `!=`, `<`, `operator float`, `new`/`delete`, safe update and delete, CA2 file migration |
| CA4 | custom exception hierarchy, function templates, class templates (`Repository<T>`, `UndoStack<T>`), STL `vector`/`list`, `sort`, `find_if`, `count_if`, undo, backup/restore, CSV export/import, versioned data file with header, corrupt-file protection |

## Data file formats

* **CA4:** 12-byte header (`BKRY`, version, count) followed by 120-byte `BatchRecord`s.
* **CA3:** 120-byte records without header (still readable).
* **CA2:** 116-byte records (still readable, loaded as Regular batches).
* The first save after loading an older file upgrades it to the CA4 format.
* A file that cannot be understood is copied to `batch.corrupt` before the program continues.

## AI-use disclosure

An AI assistant (Claude, by Anthropic) was used to help draft the CA4 source code, the test script and the report.
The code was compiled and tested as described in the report (Section 9). The author must be able to explain and modify every line in the viva.
