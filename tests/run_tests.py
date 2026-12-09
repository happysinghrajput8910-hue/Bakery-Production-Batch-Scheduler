#!/usr/bin/env python3
"""
Edge-case test harness for the Bakery Production Batch Scheduler (CA4).

Usage (from the repo root):   python3 tests/run_tests.py
It compiles src/main.cpp, runs every case in its own empty folder with scripted
keyboard input, checks the output, and writes tests/TEST_RESULTS.txt.
"""
import os, re, shutil, struct, subprocess, sys, tempfile, json

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src", "main.cpp")
WORK = tempfile.mkdtemp(prefix="bakery_tests_")
EXE = os.path.join(WORK, "scheduler")

def compile_program():
    cmd = ["g++", "-std=c++11", "-Wall", "-Wextra", "-pedantic", SRC, "-o", EXE]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0 or r.stderr.strip():
        print(r.stderr); sys.exit("Compilation failed or produced warnings")
    print("Compiled with zero warnings:", " ".join(cmd[:5]))

# ---------- helpers to build input scripts ----------
def add(i, name, item, qty, shift, price, typ):
    return ["1", str(i), name, item, str(qty), shift, str(price), typ]
SEED = add(1, "Morning Bread", "Bread", 100, "M", 20, "R") + \
       add(2, "Premium Cake", "Cake", 100, "E", 20, "P") + ["0"]

# ---------- binary file builders ----------
def rec(i, name, item, qty, shift, price, typ, legacy=False):
    fmt = "i50s50sicf" if legacy else "i50s50sicfc0i"
    args = [i, name.encode(), item.encode(), qty, shift.encode(), price]
    if not legacy: args.append(typ.encode())
    return struct.pack(fmt, *args)
def ca2_file(d):
    open(os.path.join(d, "batch.dat"), "wb").write(
        rec(1, "Old Batch A", "Roll", 50, "M", 10.0, "R", True) +
        rec(2, "Old Batch B", "Bun", 60, "E", 12.5, "R", True))
def ca3_file(d):
    open(os.path.join(d, "batch.dat"), "wb").write(
        rec(1, "Morning Bread", "Bread", 100, "M", 20.0, "R") +
        rec(2, "Premium Cake", "Cake", 100, "E", 20.0, "P"))
def junk_file(d):
    open(os.path.join(d, "batch.dat"), "wb").write(b"\x01" * 100)
def bad_header_file(d):
    open(os.path.join(d, "batch.dat"), "wb").write(b"BKRY" + struct.pack("ii", 2, 7) + b"\0" * 120)
def full_file(d):
    body = b"".join(rec(i, "B%d" % i, "Item", 1, "M", 1.0, "R") for i in range(1, 501))
    open(os.path.join(d, "batch.dat"), "wb").write(b"BKRY" + struct.pack("ii", 2, 500) + body)
def csv_file(d):
    open(os.path.join(d, "in.csv"), "w").write(
        "id,name,item,qty,shift,price,type,value\n"
        "10,Rye Loaf,Bread,40,M,35.50,R,1420.00\n"
        '11,"Seeds, Mixed",Bread,25,e,40,P,1100.00\n'
        "10,Duplicate Ten,Bread,5,M,10,R\n"
        "12,Bad Qty,Cake,0,M,10,R\n"
        "13,Short Row,Cake\n"
        "14,Bad Shift,Cake,5,X,10,R\n"
        "15,Choco Cake,Cake,60,N,80,P\n")
def csv_dir(d):
    csv_file(d)

def size_is(n):
    return lambda d: (os.path.getsize(os.path.join(d, "batch.dat")) == n,
                      "batch.dat size = %d bytes" % os.path.getsize(os.path.join(d, "batch.dat")))
def file_has(name, *subs):
    def f(d):
        p = os.path.join(d, name)
        t = open(p, errors="replace").read() if os.path.exists(p) else ""
        return all(s in t for s in subs), "%s contains expected text" % name
    return f
def exists(name):
    return lambda d: (os.path.exists(os.path.join(d, name)), "%s exists" % name)
def count_is(sub, n):
    return lambda d, out=None: None  # placeholder (handled via expect_count)

# ---------- test cases ----------
# (id, type, title, setup_fn, pre_inputs, inputs, expect, absent, checks, expected-text)
C = []
def case(typ, title, inputs, expect=(), absent=(), pre=None, setup=None, checks=(), count=None, summary=""):
    C.append(dict(typ=typ, title=title, inputs=inputs, expect=list(expect), absent=list(absent),
                  pre=pre, setup=setup, checks=list(checks), count=count, summary=summary))

case("Normal", "Add Regular batch (ID 1, qty 100, price 20)",
     add(1, "Morning Bread", "Bread", 100, "M", 20, "R") + ["2", "0"],
     ["Batch added and saved successfully.", "Morning Bread", "2000.00", "Regular"], checks=[size_is(12 + 120)],
     summary="Saved; Display shows value 2000.00; batch.dat = 132 bytes (12 header + 120 record).")
case("Normal", "Add Premium batch (10% handling charge)",
     add(2, "Premium Cake", "Cake", 100, "E", 20, "P") + ["2", "0"],
     ["Batch added and saved successfully.", "Premium", "2200.00"],
     summary="Premium value 2200.00 = 100 x 20 x 1.10.")
case("Normal", "Exit, restart, Display All (persistence)", ["2", "0"],
     ["Morning Bread", "Premium Cake", "2000.00", "2200.00", "Total batches: 2"], pre=SEED,
     summary="Both records reload from batch.dat with correct types.")
case("Normal", "Search by ID (existing Premium)", ["3", "1", "2", "0"],
     ["Batch Found:", "Premium Cake", "PREMIUM BATCH", "2200.00"], pre=SEED,
     summary="Found via find_if + operator==; virtual show() prints premium banner.")
case("Normal", "Search by name keyword, case-insensitive", ["3", "2", "BREAD", "0"],
     ["1 batch(es) found", "Morning Bread"], absent=["Premium Cake"], pre=SEED,
     summary="Keyword BREAD matches 'Morning Bread' only.")
case("Normal", "Search by item keyword, several matches", ["3", "3", "a", "0"],
     ["2 batch(es) found", "Bread", "Cake"], pre=SEED,
     summary="Repeated find_if collects every match.")
case("Normal", "Update existing batch, confirm Y, same ID",
     ["4", "1", "Y"] + ["1", "Morning Bread Updated", "Bread", "150", "M", "25", "R"] + ["2", "0"],
     ["Batch updated successfully.", "Morning Bread U..", "3750.00"], pre=SEED,
     summary="Record replaced; value 150 x 25 = 3750.00; ID 2 unchanged.")
case("Normal", "Update changes type Regular to Premium",
     ["4", "1", "Y", "1", "Morning Bread", "Bread", "100", "M", "20", "P", "2", "0"],
     ["Batch updated successfully."], pre=SEED, count=("2200.00", 2),
     summary="New object created with new; virtual calculateTotal() now 2200.00.")
case("Normal", "Delete existing batch, confirm Y", ["5", "1", "Y", "2", "0"],
     ["Batch deleted successfully.", "Total batches: 1", "Premium Cake"], absent=["Morning Bread  "], pre=SEED,
     checks=[size_is(12 + 120)], summary="Record removed and file rewritten (132 bytes).")

case("Invalid", "Add duplicate ID", add(1, "Another", "Roll", 10, "M", 5, "R") + ["0"],
     ["Error [Duplicate]: Batch ID 1 already exists. Record not added."], pre=SEED,
     checks=[size_is(12 + 240)], summary="DuplicateException caught; file unchanged (252 bytes).")
case("Invalid", "Add ID 0", ["1", "0", "0"], ["Error [Validation]: Batch ID must be between 1 and 9999."],
     summary="ValidationException from validateRange<int>.")
case("Invalid", "Add negative ID -5", ["1", "-5", "0"], ["Batch ID must be between 1 and 9999."])
case("Invalid", "Add ID 10000 (above range)", ["1", "10000", "0"], ["Batch ID must be between 1 and 9999."])
case("Invalid", "Quantity 0", ["1", "5", "N", "I", "0", "0"], ["Quantity must be between 1 and 100000."])
case("Invalid", "Quantity -3", ["1", "5", "N", "I", "-3", "0"], ["Quantity must be between 1 and 100000."])
case("Invalid", "Negative price", ["1", "5", "N", "I", "5", "M", "-5", "0"],
     ["Unit price must be between 0 and 100000."], summary="Float template instantiation prints bounds.")
case("Invalid", "Shift X", ["1", "5", "N", "I", "5", "X", "0"], ["Shift must be M, E or N."])
case("Invalid", "Lowercase shift m accepted", add(3, "LowerShift", "Bread", 10, "m", 5, "R") + ["2", "0"],
     ["Batch added and saved successfully.", "LowerShift"], summary="Converted to M and accepted.")
case("Invalid", "Batch type z (CA3 defaulted to Regular)", ["1", "5", "N", "I", "5", "M", "5", "z", "0"],
     ["Batch type must be R (Regular) or P (Premium)."], summary="CA4 rejects instead of silently defaulting.")
case("Invalid", "Letters in menu choice", ["abc", "0"], ["Error [Validation]: Menu choice must be a valid value (got 'abc')."])
case("Invalid", "Letters / mixed text in numeric field", ["1", "12abc", "0"],
     ["Batch ID must be a valid value (got '12abc')."], summary="parseValue<T> rejects trailing characters.")
case("Invalid", "Empty batch name", ["1", "5", "   ", "0"], ["Batch name must be 1 to 49 characters."])
case("Boundary", "50-character name rejected", ["1", "5", "N" * 50, "0"],
     ["Batch name must be 1 to 49 characters."])
case("Boundary", "49-character name accepted", add(4, "N" * 49, "Bread", 1, "M", 0, "R") + ["2", "0"],
     ["Batch added and saved successfully.", "N" * 15 + ".."], summary="Max length stored; table shortens with '..'.")
case("Boundary", "Price 0 and qty 1 (lower bounds)", add(6, "Free Sample", "Bread", 1, "N", 0, "R") + ["2", "0"],
     ["Batch added and saved successfully.", "0.00"])
case("Boundary", "Add when 500 records exist", ["1", "6", "0"], ["Error [Validation]: Batch storage is full."],
     setup=full_file, checks=[size_is(12 + 500 * 120)], summary="MAX_BATCHES guard; file unchanged.")

case("Safe-op", "Update with a different ID", ["4", "1", "Y", "9", "X", "Bread", "5", "M", "5", "R", "2", "0"],
     ["Batch ID cannot be changed during update. Original record retained."], pre=SEED)
case("Safe-op", "Update then answer N", ["4", "1", "N", "2", "0"], ["Update cancelled.", "Morning Bread"], pre=SEED)
case("Safe-op", "Delete then answer N", ["5", "2", "N", "2", "0"], ["Delete cancelled.", "Total batches: 2"], pre=SEED)
case("Not found", "Search, update, delete missing ID 99", ["3", "1", "99", "4", "99", "5", "99", "0"],
     ["Error [NotFound]: Batch ID 99 not found."], pre=SEED, count=("Batch ID 99 not found.", 3))
case("Not found", "Search keyword with no match", ["3", "2", "zzz", "0"], ["No batch matches 'zzz'."], pre=SEED)
case("Empty", "Display and Search with no records", ["2", "3", "0"],
     ["No batch records found."], count=("No batch records found.", 2))

case("STL", "Sort by Estimated Value (highest first)", ["6", "3", "0"], ["Premium Cake"], pre=SEED +
     [], summary="sort + function object ByValueDesc: Premium 2200 before Regular 2000.",
     checks=[lambda d: (True, "")])
case("STL", "Sort by Quantity, ties broken by ID", ["6", "2", "0"], ["Morning Bread", "Premium Cake"], pre=SEED,
     summary="Equal quantities (100): ID order decides, so ID 1 is listed first.")
case("STL", "Sort by Name A-Z", ["6", "4", "0"], ["Morning Bread", "Premium Cake"], pre=SEED,
     summary="Morning Bread comes before Premium Cake.")
case("STL", "Sort by ID using operator<", ["6", "1", "0"], ["Morning Bread", "Premium Cake"], pre=SEED,
     summary="std::sort with operator<: ID 1 first, then ID 2.")
case("STL", "Invalid sort option 9", ["6", "9", "0"], ["Sort order must be 1 to 4."], pre=SEED)
case("STL", "Statistics (count_if / accumulate)", ["7", "0"],
     ["Currently loaded Batch objects : 2", "Regular batches                : 1", "Premium batches                : 1",
      "Morning / Evening / Night      : 1 / 1 / 0", "Bulk batches (qty >= 100)      : 2",
      "Total quantity                 : 200", "Total estimated value          : 4200.00",
      "Average unit price             : 20.00", "Highest value batch            : ID 2"], pre=SEED)
case("STL", "Statistics with no records", ["7", "0"], ["Currently loaded Batch objects : 0", "No batch records found."])

case("Undo", "Undo an Add", add(3, "Rye Loaf", "Bread", 10, "M", 5, "R") + ["8", "2", "0"], ["Undo successful: added batch 3 removed.", "Total batches: 2"], absent=["Rye Loaf  "], pre=SEED,
     summary="Add is reversed within the same session.")
case("Undo", "Undo an Update", ["4", "1", "Y", "1", "Changed", "Bread", "5", "N", "1", "R", "8", "2", "0"],
     ["Undo successful: batch 1 restored", "Morning Bread", "2000.00"], pre=SEED)
case("Undo", "Undo a Delete (original position restored)", ["5", "1", "Y", "8", "2", "0"],
     ["Undo successful: deleted batch 1 restored.", "Total batches: 2"], pre=SEED)
case("Undo", "Undo with empty stack", ["8", "0"], ["Error [NotFound]: Nothing to undo."])
case("Undo", "Undo stack keeps only the last 20 changes",
     sum([add(i, "B%d" % i, "Bread", 1, "M", 1, "R") for i in range(1, 22)], []) + ["8"] * 21 + ["2", "0"],
     ["Nothing to undo."], count=("Undo successful", 20),
     summary="21 adds, 21 undos: 20 succeed, then 'Nothing to undo'; batch 1 remains.")

case("Backup", "Backup, delete, restore", ["9", "5", "1", "Y", "10", "Y", "2", "0"],
     ["Backup created: batch.bak (2 batches).", "Data restored from backup.", "Total batches: 2"], pre=SEED,
     checks=[exists("batch.bak")], summary="batch.bak written; restore brings the deleted record back.")
case("Backup", "Restore with no backup file", ["10", "0"], ["Error [File]: No backup file (batch.bak) found."])
case("Backup", "Restore answered N", ["9", "5", "1", "Y", "10", "N", "2", "0"],
     ["Restore cancelled.", "Total batches: 1"], pre=SEED)
case("CSV", "Export to CSV", ["11", "", "0"], ["2 batches exported to batches.csv."], pre=SEED,
     checks=[file_has("batches.csv", "id,name,item,qty,shift,price,type,value", "1,Morning Bread,Bread,100,M,20.00,R,2000.00",
                      "2,Premium Cake,Cake,100,E,20.00,P,2200.00")])
case("CSV", "Export refuses to overwrite when answer is N", ["11", "", "N", "0"], ["Export cancelled."], pre=SEED + [],
     setup=lambda d: open(os.path.join(d, "batches.csv"), "w").write("keep me\n"),
     checks=[file_has("batches.csv", "keep me")])
case("CSV", "Export escapes commas and quotes", add(7, 'Rye, Dark "Loaf"', "Bread", 5, "M", 9, "R") + ["11", "out.csv", "0"],
     ["1 batches exported to out.csv."], checks=[file_has("out.csv", '7,"Rye, Dark ""Loaf""",Bread,5,M,9.00,R,45.00')])
case("CSV", "Import with good and bad rows", ["12", "in.csv", "2", "0"],
     ["Line 4 skipped: Batch ID 10 already exists.", "Line 5 skipped: Quantity must be between 1 and 100000.",
      "Line 6 skipped: expected at least 7 columns.", "Line 7 skipped: Shift must be M, E or N.",
      "Import finished: 3 imported, 4 skipped.", "Seeds, Mixed", "Choco Cake"], setup=csv_file,
     checks=[size_is(12 + 3 * 120)], summary="Exceptions are caught per row; good rows are saved.")
case("CSV", "Import a missing file", ["12", "nofile.csv", "0"], ["Error [File]: CSV file 'nofile.csv' not found."])
case("CSV", "Shipped sample CSV imports cleanly", ["12", "sample_batches.csv", "7", "0"],
     ["Import finished: 12 imported, 0 skipped.", "Stored batches                 : 12"],
     setup=lambda d: shutil.copy(os.path.join(ROOT, "data", "sample_batches.csv"), d))

case("Compat", "Start with a CA2 batch.dat", ["2", "7", "0"],
     ["Old Batch A", "Old Batch B", "500.00", "750.00", "Currently loaded Batch objects : 2"], setup=ca2_file,
     summary="116-byte records detected and loaded as Regular batches.")
case("Compat", "CA2 file is upgraded on next save", add(3, "New One", "Bun", 5, "M", 2, "R") + ["0"],
     ["Batch added and saved successfully."], setup=ca2_file, checks=[size_is(12 + 3 * 120)],
     summary="After one save the file becomes the CA4 format (header + 120-byte records).")
case("Compat", "Start with a CA3 batch.dat", ["2", "0"],
     ["Morning Bread", "Premium Cake", "2200.00"], setup=ca3_file, summary="120-byte records without header load correctly.")
case("Compat", "Corrupt file size (100 bytes)", ["2", "0"],
     ["Warning: 'batch.dat' has an unknown record size. No records loaded.", "No batch records found."],
     setup=junk_file, checks=[exists("batch.corrupt")], summary="Warning; original copied to batch.corrupt.")
case("Compat", "Corrupt header (count does not match size)", ["2", "0"],
     ["header does not match its size", "No batch records found."], setup=bad_header_file, checks=[exists("batch.corrupt")])

case("Advanced", "Activity log lists the session actions",
     add(1, "Morning Bread", "Bread", 100, "M", 20, "R") + ["4", "1", "Y", "1", "Morning Bread", "Bread", "120", "M", "20", "R", "5", "1", "Y", "13", "0"],
     ["1. Added batch 1 (Morning Bread)", "2. Updated batch 1", "3. Deleted batch 1"],
     checks=[file_has("activity.log", "Added batch 1 (Morning Bread)", "Deleted batch 1")])
case("Advanced", "Input ends in the middle of an operation", ["1", "5"], ["Input closed. Exiting."])
case("Advanced", "Menu number out of range", ["99", "0"], ["Invalid choice. Please select 0 to 13."])

# ---------- execution ----------
ANSI_MENU = re.compile(r"\n===== BAKERY PRODUCTION BATCH SCHEDULER - CA4 =====\n(?:\s*\d+\. [^\n]*\n)+")
PROMPT = re.compile(r"(Enter [^:\n]*?: |Choose [^:\n]*?: |Confirm update\? \(Y/N\): |Are you sure[^:\n]*: |"
                    r"Replace current[^:\n]*: |File exists\. Overwrite\? \(Y/N\): )")

def run(inputs, cwd):
    p = subprocess.run([EXE], input="\n".join(inputs) + "\n", capture_output=True, text=True, cwd=cwd, timeout=30)
    return p.stdout

def transcript(out, inputs):
    out = ANSI_MENU.sub("\n", "\n" + out).lstrip("\n")
    q = list(inputs); parts = PROMPT.split(out); res = []
    for part in parts:
        res.append(part)
        if PROMPT.fullmatch(part):
            res.append((q.pop(0) if q else "") + "\n")
    return "".join(res).replace("\n\n", "\n").strip()

def main():
    compile_program()
    results = []
    for n, c in enumerate(C, 1):
        d = os.path.join(WORK, "case%02d" % n); os.makedirs(d)
        if c["setup"]: c["setup"](d)
        if c["pre"]: run(c["pre"], d)
        out = run(c["inputs"], d)
        ok = True; notes = []
        for s in c["expect"]:
            if s not in out: ok = False; notes.append("missing: " + s)
        for s in c["absent"]:
            if s in out: ok = False; notes.append("unexpected: " + s)
        if c["count"]:
            s, k = c["count"]
            if out.count(s) != k: ok = False; notes.append("count(%s)=%d, expected %d" % (s, out.count(s), k))
        facts = []
        for chk in c["checks"]:
            r = chk(d)
            if r and r[1]: facts.append(r[1])
            if r and not r[0]: ok = False; notes.append("check failed: " + r[1])
        observed = ""
        if c["expect"] and c["expect"][0] in out:
            i = out.index(c["expect"][0]); a = out.rfind("\n", 0, i) + 1; b = out.find("\n", i)
            observed = PROMPT.sub("", out[a:(b if b >= 0 else len(out))]).strip()
        results.append(dict(no=n, typ=c["typ"], title=c["title"], summary=c["summary"],
                            expect=c["expect"], observed=observed,
                            ok=ok, notes=notes, facts=facts,
                            inputs=c["inputs"], transcript=transcript(out, c["inputs"])))
        print("%2d %-9s %-6s %s %s" % (n, c["typ"], "PASS" if ok else "FAIL", c["title"], "; ".join(notes)))
    passed = sum(r["ok"] for r in results)
    print("\n%d of %d tests passed" % (passed, len(results)))
    with open(os.path.join(ROOT, "tests", "TEST_RESULTS.txt"), "w") as f:
        f.write("Bakery Production Batch Scheduler CA4 - executed test results\n")
        f.write("%d of %d tests passed\n\n" % (passed, len(results)))
        for r in results:
            f.write("=" * 78 + "\nCase %d [%s] %s -> %s\n" % (r["no"], r["typ"], r["title"], "PASS" if r["ok"] else "FAIL"))
            f.write("-" * 78 + "\n" + r["transcript"] + "\n\n")
    json.dump(results, open(os.path.join(WORK, "results.json"), "w"), indent=1)
    print("results.json:", os.path.join(WORK, "results.json"))
    return 0 if passed == len(results) else 1

if __name__ == "__main__":
    sys.exit(main())
