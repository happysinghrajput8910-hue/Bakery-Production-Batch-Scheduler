/*
 * Bakery Production Batch Scheduler  -  CA4 (Integrate & Defend)
 * CAP455: Object Oriented Programming using C++   |   Unit VI
 * Student : Brahmanand Singh   Roll No. RD1P2635A22
 *
 * Phase history
 *   CA1  entity class, array of objects, pointers, static/inline/friend
 *   CA2  constructors, destructor, binary file handling (seekg/seekp)
 *   CA3  inheritance, virtual functions, operators, new/delete, safe update/delete
 *   CA4  exceptions, templates, STL (vector/list/sort/find_if/count_if),
 *        undo stack, backup/restore, CSV export/import, versioned data file
 *
 * Build : g++ -std=c++11 -Wall -Wextra main.cpp -o scheduler
 */
#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include <vector>
#include <list>
#include <algorithm>
#include <numeric>
#include <iomanip>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <ctime>
#include <exception>
#include <new>
using namespace std;

const char DATA_FILE[]    = "batch.dat";
const char BACKUP_FILE[]  = "batch.bak";
const char CORRUPT_FILE[] = "batch.corrupt";
const char LOG_FILE[]     = "activity.log";
const char DEFAULT_CSV[]  = "batches.csv";
const char FILE_MAGIC[4]  = {'B', 'K', 'R', 'Y'};
const int  FILE_VERSION   = 2;
const int  MAX_BATCHES    = 500;
const int  UNDO_LIMIT     = 20;
const int  LOG_LIMIT      = 50;
const float PREMIUM_FACTOR = 1.10f;   // 10% handling charge

/* ======================= CUSTOM EXCEPTION CLASSES ======================= */
class BatchException : public exception {
public:
    enum Code { VALIDATION = 1, DUPLICATE, NOT_FOUND, FILE_ERROR, INPUT_CLOSED };
private:
    Code   code;
    string message;
public:
    BatchException(Code c, const string &m) : code(c), message(m) {}
    ~BatchException() noexcept {}
    const char *what() const noexcept override { return message.c_str(); }
    Code getCode() const { return code; }
    string codeName() const {
        switch (code) {
            case VALIDATION:   return "Validation";
            case DUPLICATE:    return "Duplicate";
            case NOT_FOUND:    return "NotFound";
            case FILE_ERROR:   return "File";
            case INPUT_CLOSED: return "InputClosed";
        }
        return "Unknown";
    }
};

class ValidationException : public BatchException {
public:
    explicit ValidationException(const string &m) : BatchException(VALIDATION, m) {}
};
class DuplicateException : public BatchException {
public:
    explicit DuplicateException(const string &m) : BatchException(DUPLICATE, m) {}
};
class NotFoundException : public BatchException {
public:
    explicit NotFoundException(const string &m) : BatchException(NOT_FOUND, m) {}
};
class FileException : public BatchException {
public:
    explicit FileException(const string &m) : BatchException(FILE_ERROR, m) {}
};
class InputClosedException : public BatchException {
public:
    InputClosedException() : BatchException(INPUT_CLOSED, "Input stream closed.") {}
};

/* ============================ FUNCTION TEMPLATES ========================= */
template <typename T>
string toStr(const T &v) {
    ostringstream o;
    o << v;
    return o.str();
}

// Convert text to any type T; the whole text must be consumed.
template <typename T>
T parseValue(const string &text, const string &field) {
    istringstream iss(text);
    T value;
    if (!(iss >> value))
        throw ValidationException(field + " must be a valid value (got '" + text + "').");
    iss >> ws;
    if (!iss.eof())
        throw ValidationException(field + " must be a valid value (got '" + text + "').");
    return value;
}

template <typename T>
void validateRange(const T &value, const T &low, const T &high, const string &field) {
    if (value < low || value > high)
        throw ValidationException(field + " must be between " + toStr(low) +
                                  " and " + toStr(high) + ".");
}

// Sum of fn(element) over a vector of any element type.
template <typename T, typename Fn>
double sumBy(const vector<T> &v, Fn fn) {
    return accumulate(v.begin(), v.end(), 0.0,
                      [&fn](double acc, const T &x) { return acc + fn(x); });
}

/* ============================ CLASS TEMPLATES ============================ */
// Owns heap objects of type T; deletes them in clear()/destructor.
template <typename T>
class Repository {
    vector<T *> items;
public:
    Repository() {}
    ~Repository() { clear(); }
    Repository(const Repository &) = delete;
    Repository &operator=(const Repository &) = delete;

    void add(T *p) { items.push_back(p); }
    void insertAt(int pos, T *p) {
        if (pos < 0 || pos > size()) pos = size();
        items.insert(items.begin() + pos, p);
    }
    void eraseAt(int pos) {
        delete items.at(pos);
        items.erase(items.begin() + pos);
    }
    void replaceAt(int pos, T *p) {
        delete items.at(pos);
        items[pos] = p;
    }
    T *at(int pos) const { return items.at(pos); }
    int size() const { return static_cast<int>(items.size()); }
    bool empty() const { return items.empty(); }
    const vector<T *> &all() const { return items; }

    template <typename Pred>
    int indexOf(Pred pred) const {
        typename vector<T *>::const_iterator it = find_if(items.begin(), items.end(), pred);
        return it == items.end() ? -1 : static_cast<int>(it - items.begin());
    }
    void swapWith(Repository &other) { items.swap(other.items); }
    void clear() {
        for (size_t i = 0; i < items.size(); ++i) delete items[i];
        items.clear();
    }
};

// Bounded LIFO stack used for Undo.
template <typename T>
class UndoStack {
    vector<T> data;
    size_t    limit;
public:
    explicit UndoStack(size_t lim = UNDO_LIMIT) : limit(lim) {}
    void push(const T &x) {
        if (data.size() == limit) data.erase(data.begin());   // drop oldest
        data.push_back(x);
    }
    T pop() {
        if (data.empty()) throw NotFoundException("Nothing to undo.");
        T x = data.back();
        data.pop_back();
        return x;
    }
    bool empty() const { return data.empty(); }
    size_t size() const { return data.size(); }
    void clear() { data.clear(); }
};

/* ========================= TEXT / INPUT HELPERS ========================== */
string trim(const string &s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}
string toLower(string s) {
    for (size_t i = 0; i < s.size(); ++i)
        s[i] = static_cast<char>(tolower(static_cast<unsigned char>(s[i])));
    return s;
}
char upperChar(char c) { return static_cast<char>(toupper(static_cast<unsigned char>(c))); }
bool containsText(const string &text, const string &key) {
    return toLower(text).find(toLower(key)) != string::npos;
}
string fit(const string &s, size_t w) {
    return s.length() <= w ? s : s.substr(0, w - 2) + "..";
}
string money(double v) {
    char buf[48];
    snprintf(buf, sizeof(buf), "%.2f", v);
    return buf;
}
string shiftName(char s) {
    return s == 'M' ? "Morning" : (s == 'E' ? "Evening" : (s == 'N' ? "Night" : "?"));
}
bool fileExists(const string &path) {
    ifstream f(path.c_str(), ios::binary);
    return f.good();
}

string readLine(const string &prompt, istream &in = cin) {
    cout << prompt;
    string line;
    if (!getline(in, line)) throw InputClosedException();
    return trim(line);
}
template <typename T>
T readValue(const string &prompt, const string &field, istream &in = cin) {
    return parseValue<T>(readLine(prompt, in), field);
}
bool confirm(const string &prompt) {
    string a = readLine(prompt);
    return !a.empty() && (a[0] == 'Y' || a[0] == 'y');
}

string csvEscape(const string &s) {
    if (s.find_first_of(",\"\n") == string::npos) return s;
    string r = "\"";
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '"') r += '"';
        r += s[i];
    }
    return r + "\"";
}
vector<string> splitCSV(const string &line) {
    vector<string> out;
    string cur;
    bool quoted = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') { cur += '"'; ++i; }
                else quoted = false;
            } else cur += c;
        } else if (c == '"') quoted = true;
        else if (c == ',') { out.push_back(trim(cur)); cur.clear(); }
        else cur += c;
    }
    out.push_back(trim(cur));
    return out;
}

/* =========================== BINARY RECORDS ============================== */
struct BatchRecord {            // CA3/CA4 record (120 bytes with g++)
    int   id;
    char  name[50];
    char  item[50];
    int   qty;
    char  shift;
    float price;
    char  batchType;            // R = Regular, P = Premium
};
struct LegacyBatchRecord {      // CA2 record (116 bytes), read-only migration
    int   id;
    char  name[50];
    char  item[50];
    int   qty;
    char  shift;
    float price;
};
struct FileHeader {             // CA4: identifies the file version
    char magic[4];
    int  version;
    int  count;
};

string fixedToString(const char *a, size_t n) {
    const void *z = memchr(a, '\0', n);
    return string(a, z ? static_cast<size_t>(static_cast<const char *>(z) - a) : n);
}

/* ============================== BATCH CLASSES ============================ */
class Batch {
protected:
    int    id;
    string name;
    string item;
    int    qty;
    char   shift;
    float  price;
    char   batchType;
    static int cnt;                         // live Batch objects
public:
    Batch() : id(0), name(""), item(""), qty(0), shift('M'), price(0.0f), batchType('R') { ++cnt; }
    Batch(int x, const string &n, const string &it, int q, char s, float p, char t = 'R')
        : id(x), name(n), item(it), qty(q), shift(s), price(p), batchType(t) { ++cnt; }
    Batch(const Batch &b)
        : id(b.id), name(b.name), item(b.item), qty(b.qty), shift(b.shift),
          price(b.price), batchType(b.batchType) { ++cnt; }
    Batch &operator=(const Batch &) = default;
    virtual ~Batch() { --cnt; }

    int    getID() const { return id; }
    string getName() const { return name; }
    string getItem() const { return item; }
    int    getQty() const { return qty; }
    char   getShift() const { return shift; }
    float  getPrice() const { return price; }
    char   getBatchType() const { return batchType; }
    static int getCount() { return cnt; }

    virtual string typeName() const { return "Regular"; }
    virtual float  calculateTotal() const { return qty * price; }
    virtual void   show() const;

    operator float() const { return price; }           // class -> basic conversion

    bool operator==(const Batch &b) const { return id == b.id; }
    bool operator!=(const Batch &b) const { return !(*this == b); }
    bool operator<(const Batch &b) const { return id < b.id; }

    void validate() const;                             // throws ValidationException
    BatchRecord makeRecord() const;
    void loadRecord(const BatchRecord &r);
    void loadLegacyRecord(const LegacyBatchRecord &r);
    void printRow() const;
    static void printHeader();
    string toCSV() const;

    friend ostream &operator<<(ostream &out, const Batch &b);
    friend istream &operator>>(istream &in, Batch &b);
};
int Batch::cnt = 0;

class RegularBatch : public Batch {
public:
    RegularBatch() : Batch() { batchType = 'R'; }
    RegularBatch(int x, const string &n, const string &it, int q, char s, float p)
        : Batch(x, n, it, q, s, p, 'R') {}
    string typeName() const override { return "Regular"; }
    float calculateTotal() const override { return qty * price; }
};

class PremiumBatch : public Batch {
public:
    PremiumBatch() : Batch() { batchType = 'P'; }
    PremiumBatch(int x, const string &n, const string &it, int q, char s, float p)
        : Batch(x, n, it, q, s, p, 'P') {}
    string typeName() const override { return "Premium"; }
    float calculateTotal() const override { return qty * price * PREMIUM_FACTOR; }
    void show() const override {
        cout << "** PREMIUM BATCH (10% handling charge included) **\n";
        Batch::show();
    }
};

void Batch::show() const { cout << *this; }

void Batch::validate() const {
    validateRange<int>(id, 1, 9999, "Batch ID");
    if (name.empty() || name.length() >= 50)
        throw ValidationException("Batch name must be 1 to 49 characters.");
    if (item.empty() || item.length() >= 50)
        throw ValidationException("Bakery item must be 1 to 49 characters.");
    validateRange<int>(qty, 1, 100000, "Quantity");
    if (shift != 'M' && shift != 'E' && shift != 'N')
        throw ValidationException("Shift must be M, E or N.");
    validateRange<float>(price, 0.0f, 100000.0f, "Unit price");
    if (batchType != 'R' && batchType != 'P')
        throw ValidationException("Batch type must be R (Regular) or P (Premium).");
}

BatchRecord Batch::makeRecord() const {
    BatchRecord r;
    memset(&r, 0, sizeof(r));
    r.id = id;
    snprintf(r.name, sizeof(r.name), "%s", name.c_str());
    snprintf(r.item, sizeof(r.item), "%s", item.c_str());
    r.qty = qty;
    r.shift = shift;
    r.price = price;
    r.batchType = batchType;
    return r;
}
void Batch::loadRecord(const BatchRecord &r) {
    id = r.id;
    name = fixedToString(r.name, sizeof(r.name));
    item = fixedToString(r.item, sizeof(r.item));
    qty = r.qty; shift = r.shift; price = r.price; batchType = r.batchType;
}
void Batch::loadLegacyRecord(const LegacyBatchRecord &r) {
    id = r.id;
    name = fixedToString(r.name, sizeof(r.name));
    item = fixedToString(r.item, sizeof(r.item));
    qty = r.qty; shift = r.shift; price = r.price; batchType = 'R';
}

void Batch::printHeader() {
    ostringstream h;
    h << left << setw(5) << "ID" << setw(18) << "Name" << setw(14) << "Item"
      << setw(7) << "Qty" << setw(6) << "Shift" << setw(10) << "Price"
      << setw(9) << "Type" << right << setw(11) << "Value";
    cout << h.str() << "\n" << string(h.str().length(), '-') << "\n";
}
void Batch::printRow() const {
    ostringstream r;
    r << left << setw(5) << id << setw(18) << fit(name, 17) << setw(14) << fit(item, 13)
      << setw(7) << qty << setw(6) << shift << setw(10) << money(price)
      << setw(9) << typeName() << right << setw(11) << money(calculateTotal());
    cout << r.str() << "\n";
}
string Batch::toCSV() const {
    return toStr(id) + "," + csvEscape(name) + "," + csvEscape(item) + "," + toStr(qty) + "," +
           string(1, shift) + "," + money(price) + "," + string(1, batchType) + "," +
           money(calculateTotal());
}

ostream &operator<<(ostream &out, const Batch &b) {
    out << "Batch ID        : " << b.id << "\n"
        << "Batch Name      : " << b.name << "\n"
        << "Bakery Item     : " << b.item << "\n"
        << "Quantity        : " << b.qty << "\n"
        << "Shift           : " << b.shift << " (" << shiftName(b.shift) << ")\n"
        << "Unit Price      : " << money(b.price) << "\n"
        << "Batch Type      : " << b.typeName() << "\n"
        << "Estimated Value : " << money(b.calculateTotal()) << "\n";
    return out;
}

// Reads one batch from the keyboard; every field is validated, errors are thrown.
istream &operator>>(istream &in, Batch &b) {
    b.id = readValue<int>("Enter Batch ID (1-9999): ", "Batch ID", in);
    validateRange<int>(b.id, 1, 9999, "Batch ID");
    b.name = readLine("Enter Batch Name: ", in);
    if (b.name.empty() || b.name.length() >= 50)
        throw ValidationException("Batch name must be 1 to 49 characters.");
    b.item = readLine("Enter Bakery Item: ", in);
    if (b.item.empty() || b.item.length() >= 50)
        throw ValidationException("Bakery item must be 1 to 49 characters.");
    b.qty = readValue<int>("Enter Quantity: ", "Quantity", in);
    validateRange<int>(b.qty, 1, 100000, "Quantity");
    b.shift = upperChar(readValue<char>("Enter Shift (M/E/N): ", "Shift", in));
    if (b.shift != 'M' && b.shift != 'E' && b.shift != 'N')
        throw ValidationException("Shift must be M, E or N.");
    b.price = readValue<float>("Enter Unit Price: ", "Unit price", in);
    validateRange<float>(b.price, 0.0f, 100000.0f, "Unit price");
    b.batchType = upperChar(readValue<char>("Enter Batch Type (R=Regular, P=Premium): ",
                                            "Batch type", in));
    b.validate();
    return in;
}

// Factory functions: create the correct derived object with new.
Batch *makeObject(char type) {
    if (type == 'P' || type == 'p') return new PremiumBatch();
    return new RegularBatch();
}
Batch *cloneAsType(const Batch &src) {
    Batch *p = makeObject(src.getBatchType());
    p->loadRecord(src.makeRecord());
    return p;
}

/* ======================= UNDO ACTION (stored by value) =================== */
struct UndoAction {
    char        kind;      // 'A' add, 'U' update, 'D' delete
    int         index;
    BatchRecord before;
    BatchRecord after;
};

/* ============================ BATCH MANAGER ============================== */
class BatchManager {
    Repository<Batch>  repo;
    UndoStack<UndoAction> undo;
    list<string>       activity;

    int  findIndex(int id) const;
    void log(const string &msg);
    void commit() { writeFile(DATA_FILE); }
    void writeFile(const string &path) const;
    static void readFile(const string &path, Repository<Batch> &out);
    static void copyFile(const string &from, const string &to);
    static void printTable(const vector<Batch *> &rows);
public:
    BatchManager() : undo(UNDO_LIMIT) {}
    void load();
    void addBatch();
    void displayAll() const;
    void searchBatch() const;
    void updateBatch();
    void deleteBatch();
    void sortAndDisplay() const;
    void statistics() const;
    void undoLast();
    void backupData();
    void restoreData();
    void exportCSV() const;
    void importCSV();
    void showLog() const;
};

int BatchManager::findIndex(int id) const {
    Batch key(id, "", "", 0, 'M', 0.0f);                   // search key compared with operator==
    return repo.indexOf([&key](const Batch *b) { return *b == key; });
}

void BatchManager::log(const string &msg) {
    activity.push_back(msg);
    if (static_cast<int>(activity.size()) > LOG_LIMIT) activity.pop_front();
    ofstream f(LOG_FILE, ios::app);                        // logging must never stop the program
    if (f) {
        time_t t = time(0);
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&t));
        f << buf << "  " << msg << "\n";
    }
}

void BatchManager::writeFile(const string &path) const {
    ofstream fout(path.c_str(), ios::binary | ios::trunc);
    if (!fout) throw FileException("Unable to write file '" + path + "'. Changes are kept in memory only.");
    FileHeader h;
    memset(&h, 0, sizeof(h));
    memcpy(h.magic, FILE_MAGIC, 4);
    h.version = FILE_VERSION;
    h.count = repo.size();
    fout.write(reinterpret_cast<const char *>(&h), sizeof(h));
    for (int i = 0; i < repo.size(); ++i) {
        BatchRecord r = repo.at(i)->makeRecord();
        fout.write(reinterpret_cast<const char *>(&r), sizeof(r));
    }
    fout.close();
    if (!fout) throw FileException("Write to '" + path + "' failed. Changes are kept in memory only.");
}

// Reads CA4 (header), CA3 (BatchRecord) or CA2 (LegacyBatchRecord) files.
void BatchManager::readFile(const string &path, Repository<Batch> &out) {
    ifstream fin(path.c_str(), ios::binary);
    if (!fin) return;                                      // first run: no file yet
    fin.seekg(0, ios::end);
    streamoff bytes = fin.tellg();
    fin.seekg(0, ios::beg);
    if (bytes <= 0) return;

    if (bytes >= static_cast<streamoff>(sizeof(FileHeader))) {
        FileHeader h;
        fin.read(reinterpret_cast<char *>(&h), sizeof(h));
        if (memcmp(h.magic, FILE_MAGIC, 4) == 0) {
            if (h.count < 0 || h.count > MAX_BATCHES ||
                bytes != static_cast<streamoff>(sizeof(FileHeader)) +
                         static_cast<streamoff>(h.count) * static_cast<streamoff>(sizeof(BatchRecord)))
                throw FileException("'" + path + "' header does not match its size (file may be corrupt).");
            for (int i = 0; i < h.count; ++i) {
                BatchRecord r;
                if (!fin.read(reinterpret_cast<char *>(&r), sizeof(r)))
                    throw FileException("'" + path + "' ended unexpectedly.");
                Batch *p = makeObject(r.batchType);
                p->loadRecord(r);
                out.add(p);
            }
            return;
        }
        fin.clear();
        fin.seekg(0, ios::beg);
    }
    if (bytes % static_cast<streamoff>(sizeof(BatchRecord)) == 0) {          // CA3 format
        BatchRecord r;
        while (out.size() < MAX_BATCHES && fin.read(reinterpret_cast<char *>(&r), sizeof(r))) {
            Batch *p = makeObject(r.batchType);
            p->loadRecord(r);
            out.add(p);
        }
    } else if (bytes % static_cast<streamoff>(sizeof(LegacyBatchRecord)) == 0) {   // CA2 format
        LegacyBatchRecord old;
        while (out.size() < MAX_BATCHES && fin.read(reinterpret_cast<char *>(&old), sizeof(old))) {
            Batch *p = new RegularBatch();
            p->loadLegacyRecord(old);
            out.add(p);
        }
    } else {
        throw FileException("'" + path + "' has an unknown record size.");
    }
}

void BatchManager::copyFile(const string &from, const string &to) {
    ifstream in(from.c_str(), ios::binary);
    if (!in) throw FileException("Cannot open '" + from + "'.");
    ofstream out(to.c_str(), ios::binary | ios::trunc);
    if (!out) throw FileException("Cannot create '" + to + "'.");
    char buf[4096];
    while (in.read(buf, sizeof(buf)) || in.gcount() > 0) out.write(buf, in.gcount());
}

void BatchManager::load() {
    Repository<Batch> loaded;
    try {
        readFile(DATA_FILE, loaded);
    } catch (const FileException &) {
        try { copyFile(DATA_FILE, CORRUPT_FILE); } catch (const FileException &) {}
        throw;                                             // main() prints the warning
    }
    repo.swapWith(loaded);
}

void BatchManager::printTable(const vector<Batch *> &rows) {
    Batch::printHeader();
    for (size_t i = 0; i < rows.size(); ++i) rows[i]->printRow();
}

/* ------------------------------- CREATE ---------------------------------- */
void BatchManager::addBatch() {
    if (repo.size() >= MAX_BATCHES) throw ValidationException("Batch storage is full.");
    RegularBatch temp;
    cin >> temp;                                           // may throw ValidationException
    if (findIndex(temp.getID()) != -1)
        throw DuplicateException("Batch ID " + toStr(temp.getID()) + " already exists. Record not added.");
    Batch *b = cloneAsType(temp);
    repo.add(b);
    UndoAction a;
    a.kind = 'A'; a.index = repo.size() - 1; a.before = BatchRecord(); a.after = b->makeRecord();
    undo.push(a);
    log("Added batch " + toStr(b->getID()) + " (" + b->getName() + ")");
    commit();
    cout << "Batch added and saved successfully.\n";
}

/* -------------------------------- READ ----------------------------------- */
void BatchManager::displayAll() const {
    if (repo.empty()) { cout << "No batch records found.\n"; return; }
    cout << "\n===== SAVED BATCH RECORDS =====\n";
    printTable(repo.all());
    cout << "Total batches: " << repo.size() << "\n";
}

void BatchManager::searchBatch() const {
    if (repo.empty()) throw NotFoundException("No batch records found.");
    cout << "1. By Batch ID\n2. By Batch Name (keyword)\n3. By Bakery Item (keyword)\n";
    int c = readValue<int>("Choose search type: ", "Search type");
    const vector<Batch *> &v = repo.all();
    if (c == 1) {
        int id = readValue<int>("Enter Batch ID to search: ", "Batch ID");
        int idx = findIndex(id);
        if (idx == -1) throw NotFoundException("Batch ID " + toStr(id) + " not found.");
        cout << "\nBatch Found:\n";
        repo.at(idx)->show();
    } else if (c == 2 || c == 3) {
        string key = readLine(c == 2 ? "Enter name keyword: " : "Enter item keyword: ");
        if (key.empty()) throw ValidationException("Keyword must not be empty.");
        vector<Batch *> found;
        vector<Batch *>::const_iterator it = v.begin();
        while ((it = find_if(it, v.end(), [&](const Batch *b) {
                    return containsText(c == 2 ? b->getName() : b->getItem(), key);
                })) != v.end()) {
            found.push_back(*it);
            ++it;
        }
        if (found.empty()) throw NotFoundException("No batch matches '" + key + "'.");
        cout << "\n" << found.size() << " batch(es) found:\n";
        printTable(found);
    } else {
        throw ValidationException("Search type must be 1, 2 or 3.");
    }
}

/* ------------------------------- UPDATE ---------------------------------- */
void BatchManager::updateBatch() {
    int id = readValue<int>("Enter Batch ID to update: ", "Batch ID");
    int idx = findIndex(id);
    if (idx == -1) throw NotFoundException("Batch ID " + toStr(id) + " not found.");
    cout << "Current Record:\n";
    repo.at(idx)->show();
    if (!confirm("Confirm update? (Y/N): ")) { cout << "Update cancelled.\n"; return; }
    RegularBatch temp;
    cin >> temp;
    if (temp.getID() != id)
        throw ValidationException("Batch ID cannot be changed during update. Original record retained.");
    UndoAction a;
    a.kind = 'U'; a.index = idx; a.before = repo.at(idx)->makeRecord();
    Batch *nb = cloneAsType(temp);
    a.after = nb->makeRecord();
    repo.replaceAt(idx, nb);                               // old object deleted here
    undo.push(a);
    log("Updated batch " + toStr(id));
    commit();
    cout << "Batch updated successfully.\n";
}

/* ------------------------------- DELETE ---------------------------------- */
void BatchManager::deleteBatch() {
    int id = readValue<int>("Enter Batch ID to delete: ", "Batch ID");
    int idx = findIndex(id);
    if (idx == -1) throw NotFoundException("Batch ID " + toStr(id) + " not found.");
    cout << "Record selected for deletion:\n";
    repo.at(idx)->show();
    if (!confirm("Are you sure you want to delete this batch? (Y/N): ")) {
        cout << "Delete cancelled.\n";
        return;
    }
    UndoAction a;
    a.kind = 'D'; a.index = idx; a.before = repo.at(idx)->makeRecord(); a.after = BatchRecord();
    repo.eraseAt(idx);
    undo.push(a);
    log("Deleted batch " + toStr(id));
    commit();
    cout << "Batch deleted successfully.\n";
}

/* --------------------------- SORT (STL sort) ----------------------------- */
struct ByValueDesc {                                       // function object
    bool operator()(const Batch *a, const Batch *b) const {
        if (a->calculateTotal() != b->calculateTotal()) return a->calculateTotal() > b->calculateTotal();
        return a->getID() < b->getID();
    }
};

void BatchManager::sortAndDisplay() const {
    if (repo.empty()) { cout << "No batch records found.\n"; return; }
    cout << "1. By ID (ascending)\n2. By Quantity (highest first)\n"
         << "3. By Estimated Value (highest first)\n4. By Batch Name (A-Z)\n";
    int c = readValue<int>("Choose sort order: ", "Sort order");
    vector<Batch *> view(repo.all());                      // copy: stored order is not disturbed
    switch (c) {
        case 1:
            sort(view.begin(), view.end(), [](const Batch *a, const Batch *b) { return *a < *b; });
            break;
        case 2:
            sort(view.begin(), view.end(), [](const Batch *a, const Batch *b) {
                if (a->getQty() != b->getQty()) return a->getQty() > b->getQty();
                return a->getID() < b->getID();
            });
            break;
        case 3:
            sort(view.begin(), view.end(), ByValueDesc());
            break;
        case 4:
            sort(view.begin(), view.end(), [](const Batch *a, const Batch *b) {
                string x = toLower(a->getName()), y = toLower(b->getName());
                if (x != y) return x < y;
                return a->getID() < b->getID();
            });
            break;
        default:
            throw ValidationException("Sort order must be 1 to 4.");
    }
    cout << "\n";
    printTable(view);
}

/* ------------------- STATISTICS (count_if, accumulate) ------------------- */
void BatchManager::statistics() const {
    cout << "\n===== BATCH STATISTICS =====\n";
    cout << "Currently loaded Batch objects : " << Batch::getCount() << "\n";
    if (repo.empty()) { cout << "No batch records found.\n"; return; }
    const vector<Batch *> &v = repo.all();
    long regular = count_if(v.begin(), v.end(), [](const Batch *b) { return b->getBatchType() == 'R'; });
    long premium = count_if(v.begin(), v.end(), [](const Batch *b) { return b->getBatchType() == 'P'; });
    long morning = count_if(v.begin(), v.end(), [](const Batch *b) { return b->getShift() == 'M'; });
    long evening = count_if(v.begin(), v.end(), [](const Batch *b) { return b->getShift() == 'E'; });
    long night   = count_if(v.begin(), v.end(), [](const Batch *b) { return b->getShift() == 'N'; });
    long bulk    = count_if(v.begin(), v.end(), [](const Batch *b) { return b->getQty() >= 100; });
    double totalQty   = sumBy(v, [](const Batch *b) { return static_cast<double>(b->getQty()); });
    double totalValue = sumBy(v, [](const Batch *b) { return static_cast<double>(b->calculateTotal()); });
    double avgPrice   = sumBy(v, [](const Batch *b) { return static_cast<double>(static_cast<float>(*b)); }) / v.size();
    // ByValueDesc orders "highest first", so min_element gives the highest-value batch.
    vector<Batch *>::const_iterator top = min_element(v.begin(), v.end(), ByValueDesc());
    cout << "Stored batches                 : " << v.size() << "\n"
         << "Regular batches                : " << regular << "\n"
         << "Premium batches                : " << premium << "\n"
         << "Morning / Evening / Night      : " << morning << " / " << evening << " / " << night << "\n"
         << "Bulk batches (qty >= 100)      : " << bulk << "\n"
         << "Total quantity                 : " << static_cast<long long>(totalQty) << "\n"
         << "Total estimated value          : " << money(totalValue) << "\n"
         << "Average unit price             : " << money(avgPrice) << "\n"
         << "Highest value batch            : ID " << (*top)->getID() << " (" << (*top)->getName()
         << ") = " << money((*top)->calculateTotal()) << "\n";
}

/* -------------------------------- UNDO ----------------------------------- */
void BatchManager::undoLast() {
    UndoAction a = undo.pop();                             // throws NotFoundException if empty
    if (a.kind == 'A') {
        int idx = findIndex(a.after.id);
        if (idx == -1) throw NotFoundException("Cannot undo: batch " + toStr(a.after.id) + " no longer exists.");
        repo.eraseAt(idx);
        log("Undo: removed added batch " + toStr(a.after.id));
        cout << "Undo successful: added batch " << a.after.id << " removed.\n";
    } else if (a.kind == 'U') {
        int idx = findIndex(a.before.id);
        if (idx == -1) throw NotFoundException("Cannot undo: batch " + toStr(a.before.id) + " no longer exists.");
        Batch *p = makeObject(a.before.batchType);
        p->loadRecord(a.before);
        repo.replaceAt(idx, p);
        log("Undo: restored old values of batch " + toStr(a.before.id));
        cout << "Undo successful: batch " << a.before.id << " restored to its previous values.\n";
    } else {
        Batch *p = makeObject(a.before.batchType);
        p->loadRecord(a.before);
        repo.insertAt(a.index, p);
        log("Undo: restored deleted batch " + toStr(a.before.id));
        cout << "Undo successful: deleted batch " << a.before.id << " restored.\n";
    }
    commit();
}

/* --------------------------- BACKUP / RESTORE ---------------------------- */
void BatchManager::backupData() {
    writeFile(BACKUP_FILE);
    log("Backup written to " + string(BACKUP_FILE));
    cout << "Backup created: " << BACKUP_FILE << " (" << repo.size() << " batches).\n";
}

void BatchManager::restoreData() {
    if (!fileExists(BACKUP_FILE)) throw FileException("No backup file (" + string(BACKUP_FILE) + ") found.");
    Repository<Batch> restored;
    readFile(BACKUP_FILE, restored);                       // validated before anything is replaced
    cout << "Backup contains " << restored.size() << " batches; current data has " << repo.size() << ".\n";
    if (!confirm("Replace current data with the backup? (Y/N): ")) {
        cout << "Restore cancelled.\n";
        return;
    }
    repo.swapWith(restored);
    undo.clear();
    commit();
    log("Restored data from " + string(BACKUP_FILE));
    cout << "Data restored from backup.\n";
}

/* ------------------------------ CSV EXPORT/IMPORT ------------------------ */
void BatchManager::exportCSV() const {
    if (repo.empty()) { cout << "No batch records to export.\n"; return; }
    string name = readLine(string("Enter CSV file name to export [") + DEFAULT_CSV + "]: ");
    if (name.empty()) name = DEFAULT_CSV;
    if (fileExists(name) && !confirm("File exists. Overwrite? (Y/N): ")) {
        cout << "Export cancelled.\n";
        return;
    }
    ofstream f(name.c_str(), ios::trunc);
    if (!f) throw FileException("Cannot create '" + name + "'.");
    f << "id,name,item,qty,shift,price,type,value\n";
    for (int i = 0; i < repo.size(); ++i) f << repo.at(i)->toCSV() << "\n";
    f.close();
    if (!f) throw FileException("Writing '" + name + "' failed.");
    cout << repo.size() << " batches exported to " << name << ".\n";
}

void BatchManager::importCSV() {
    string name = readLine(string("Enter CSV file name to import [") + DEFAULT_CSV + "]: ");
    if (name.empty()) name = DEFAULT_CSV;
    ifstream f(name.c_str());
    if (!f) throw FileException("CSV file '" + name + "' not found.");
    string line;
    int lineNo = 0, imported = 0, skipped = 0;
    while (getline(f, line)) {
        ++lineNo;
        line = trim(line);
        if (line.empty()) continue;
        vector<string> c = splitCSV(line);
        if (lineNo == 1 && toLower(c[0]) == "id") continue;          // header row
        try {
            if (c.size() < 7) throw ValidationException("expected at least 7 columns.");
            if (repo.size() >= MAX_BATCHES) throw ValidationException("batch storage is full.");
            Batch tmp(parseValue<int>(c[0], "Batch ID"), c[1], c[2],
                      parseValue<int>(c[3], "Quantity"),
                      upperChar(parseValue<char>(c[4], "Shift")),
                      parseValue<float>(c[5], "Unit price"),
                      upperChar(parseValue<char>(c[6], "Batch type")));
            tmp.validate();
            if (findIndex(tmp.getID()) != -1)
                throw DuplicateException("Batch ID " + toStr(tmp.getID()) + " already exists.");
            repo.add(cloneAsType(tmp));
            ++imported;
        } catch (const BatchException &e) {                          // one bad row must not stop the import
            ++skipped;
            cout << "Line " << lineNo << " skipped: " << e.what() << "\n";
        }
    }
    cout << "Import finished: " << imported << " imported, " << skipped << " skipped.\n";
    if (imported > 0) {
        undo.clear();                                                 // bulk change: single undo not possible
        log("Imported " + toStr(imported) + " batches from " + name);
        commit();
    }
}

/* ------------------------------ ACTIVITY LOG ----------------------------- */
void BatchManager::showLog() const {
    if (activity.empty()) { cout << "No activity recorded in this session.\n"; return; }
    cout << "\n===== ACTIVITY LOG (this session) =====\n";
    int n = 1;
    for (list<string>::const_iterator it = activity.begin(); it != activity.end(); ++it)
        cout << n++ << ". " << *it << "\n";
}

/* ================================== MAIN ================================= */
void showMenu() {
    cout << "\n===== BAKERY PRODUCTION BATCH SCHEDULER - CA4 =====\n"
        << " 1. Add Batch\n"
        << " 2. Display All Batches\n"
        << " 3. Search Batch\n"
        << " 4. Update Batch\n"
        << " 5. Delete Batch\n"
        << " 6. Sort and Display\n"
        << " 7. Statistics Report\n"
        << " 8. Undo Last Change\n"
        << " 9. Backup Data\n"
        << "10. Restore From Backup\n"
        << "11. Export to CSV\n"
        << "12. Import From CSV\n"
        << "13. Activity Log\n"
        << " 0. Exit\n";
}

int main() {
    BatchManager mgr;
    try {
        mgr.load();
    } catch (const BatchException &e) {
        cout << "Warning: " << e.what() << " No records loaded.\n";
    }
    int choice = -1;
    do {
        showMenu();
        choice = -1;
        try {
            choice = readValue<int>("Enter Your Choice: ", "Menu choice");
            switch (choice) {
                case 1:  mgr.addBatch();      break;
                case 2:  mgr.displayAll();    break;
                case 3:  mgr.searchBatch();   break;
                case 4:  mgr.updateBatch();   break;
                case 5:  mgr.deleteBatch();   break;
                case 6:  mgr.sortAndDisplay(); break;
                case 7:  mgr.statistics();    break;
                case 8:  mgr.undoLast();      break;
                case 9:  mgr.backupData();    break;
                case 10: mgr.restoreData();   break;
                case 11: mgr.exportCSV();     break;
                case 12: mgr.importCSV();     break;
                case 13: mgr.showLog();       break;
                case 0:  cout << "Thank You for Using Bakery Scheduler!\n"; break;
                default: cout << "Invalid choice. Please select 0 to 13.\n";
            }
        } catch (const InputClosedException &) {
            cout << "\nInput closed. Exiting.\n";
            choice = 0;
        } catch (const BatchException &e) {
            cout << "Error [" << e.codeName() << "]: " << e.what() << "\n";
        } catch (const bad_alloc &) {
            cout << "Error: out of memory.\n";
        } catch (const exception &e) {
            cout << "Unexpected error: " << e.what() << "\n";
        }
    } while (choice != 0);
    return 0;                                                     // Repository destructor frees all objects
}
