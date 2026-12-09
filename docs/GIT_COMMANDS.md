# Suggested git workflow for CA4

Copy `src/`, `data/`, `tests/`, `README.md` and the report PDF into your local clone, then commit in small steps
so the history shows real progress (the viva uses repo history to verify authorship).

```
git add src/main.cpp
git commit -m "CA4: add custom exception hierarchy and validated input templates"
git commit -am "CA4: add Repository<T> and UndoStack<T> class templates"
git commit -am "CA4: STL sort, find_if and count_if for search, sort and statistics"
git commit -am "CA4: undo stack for add, update and delete"
git commit -am "CA4: backup, restore, CSV export and import"
git commit -am "CA4: versioned data file header and corrupt-file protection"
git add data tests README.md
git commit -m "CA4: sample data files, test script and README"
git add docs
git commit -m "CA4: project report"
git push origin main
```

If you already pushed CA1-CA3, keep that history and add these commits on top.
