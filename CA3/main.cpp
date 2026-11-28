#include <iostream>
#include <string>
#include <fstream>
#include <limits>
#include <cstdio>
using namespace std;

const char DATA_FILE[] = "batch.dat";
const int MAX_BATCHES = 200;

// CA3 record extends the CA2 fixed-size record with one type marker.
struct BatchRecord {
    int id;
    char name[50];
    char item[50];
    int qty;
    char shift;
    float price;
    char batchType; // R = RegularBatch, P = PremiumBatch
};

// Exact CA2 layout, used only to read and migrate older batch.dat files.
struct LegacyBatchRecord {
    int id;
    char name[50];
    char item[50];
    int qty;
    char shift;
    float price;
};

class Batch {
protected:
    int id;
    string name;
    string item;
    int qty;
    char shift;
    float price;
    char batchType;
    static int cnt;
public:
    Batch() : id(0), name(""), item(""), qty(0), shift('M'), price(0.0f), batchType('R') { ++cnt; }
    Batch(int x, string n, string it, int q, char s, float p, char t='R')
        : id(x), name(n), item(it), qty(q), shift(s), price(p), batchType(t) { ++cnt; }
    Batch(const Batch &b)
        : id(b.id), name(b.name), item(b.item), qty(b.qty), shift(b.shift), price(b.price), batchType(b.batchType) { ++cnt; }
    virtual ~Batch() { --cnt; }

    int getID() const { return id; }
    char getBatchType() const { return batchType; }
    static int getCount() { return cnt; }
    virtual string typeName() const { return "Regular"; }
    virtual float calculateTotal() const { return qty * price; }
    virtual void show() const;

    // Class-to-basic conversion: a Batch can be converted to its unit price.
    operator float() const { return price; }

    // Operator overloading required in CA3.
    bool operator==(const Batch &b) const { return id == b.id; }
    bool operator<(const Batch &b) const { return id < b.id; }
    bool operator!=(const Batch &b) const { return !(*this == b); }

    BatchRecord makeRecord() const;
    void loadRecord(const BatchRecord &r);
    void loadLegacyRecord(const LegacyBatchRecord &r);
    friend ostream& operator<<(ostream &out, const Batch &b);
    friend istream& operator>>(istream &in, Batch &b);
};

int Batch::cnt = 0;

class RegularBatch : public Batch {
public:
    RegularBatch() : Batch() { batchType = 'R'; }
    RegularBatch(int x, string n, string it, int q, char s, float p)
        : Batch(x, n, it, q, s, p, 'R') {}
    string typeName() const override { return "Regular"; }
    float calculateTotal() const override { return qty * price; }
};

class PremiumBatch : public Batch {
public:
    PremiumBatch() : Batch() { batchType = 'P'; }
    PremiumBatch(int x, string n, string it, int q, char s, float p)
        : Batch(x, n, it, q, s, p, 'P') {}
    string typeName() const override { return "Premium"; }
    float calculateTotal() const override { return qty * price * 1.10f; } // 10% premium handling charge
};

void Batch::show() const { cout << *this; }

ostream& operator<<(ostream &out, const Batch &b) {
    out << "Batch ID: " << b.id << "\n"
        << "Batch Name: " << b.name << "\n"
        << "Bakery Item: " << b.item << "\n"
        << "Quantity: " << b.qty << "\n"
        << "Shift: " << b.shift << "\n"
        << "Unit Price: " << b.price << "\n"
        << "Batch Type: " << b.typeName() << "\n"
        << "Estimated Batch Value: " << b.calculateTotal() << "\n";
    return out;
}

istream& operator>>(istream &in, Batch &b) {
    cout << "Enter Batch ID: "; in >> b.id;
    in.ignore(numeric_limits<streamsize>::max(), '\n');
    cout << "Enter Batch Name: "; getline(in, b.name);
    cout << "Enter Bakery Item: "; getline(in, b.item);
    cout << "Enter Quantity: "; in >> b.qty;
    cout << "Enter Shift (M/E/N): "; in >> b.shift;
    cout << "Enter Unit Price: "; in >> b.price;
    cout << "Batch Type (R=Regular, P=Premium): "; in >> b.batchType;
    if (b.batchType != 'P' && b.batchType != 'p') b.batchType = 'R';
    else b.batchType = 'P';
    if (b.shift >= 'a' && b.shift <= 'z') b.shift = static_cast<char>(b.shift - 'a' + 'A');
    if (b.qty <= 0 || b.price < 0.0f ||
        (b.shift != 'M' && b.shift != 'E' && b.shift != 'N') ||
        b.name.empty() || b.item.empty() || b.name.length() >= 50 || b.item.length() >= 50) {
        cout << "Invalid batch details. Use a positive quantity, non-negative price, M/E/N shift, and names under 50 characters.\n";
        in.setstate(ios::failbit);
    }
    return in;
}

BatchRecord Batch::makeRecord() const {
    BatchRecord r{};
    r.id = id;
    snprintf(r.name, sizeof(r.name), "%s", name.c_str());
    snprintf(r.item, sizeof(r.item), "%s", item.c_str());
    r.qty = qty; r.shift = shift; r.price = price; r.batchType = batchType;
    return r;
}

void Batch::loadRecord(const BatchRecord &r) {
    id = r.id; name = r.name; item = r.item; qty = r.qty;
    shift = r.shift; price = r.price; batchType = r.batchType;
}

void Batch::loadLegacyRecord(const LegacyBatchRecord &r) {
    id = r.id; name = r.name; item = r.item; qty = r.qty;
    shift = r.shift; price = r.price; batchType = 'R';
}

Batch* makeObject(char type) {
    if (type == 'P' || type == 'p') return new PremiumBatch();
    return new RegularBatch();
}

void clearObjects(Batch *batches[], int &count) {
    for (int i = 0; i < count; ++i) delete batches[i];
    count = 0;
}

// Reads both the CA3 record format and the older CA2 record format.
bool loadAll(Batch *batches[], int &count) {
    count = 0;
    ifstream fin(DATA_FILE, ios::binary);
    if (!fin) return true; // first run: no data file yet
    fin.seekg(0, ios::end);
    streamoff bytes = fin.tellg();
    fin.seekg(0, ios::beg);
    if (bytes == 0) return true;

    if (bytes % static_cast<streamoff>(sizeof(BatchRecord)) == 0) {
        BatchRecord r;
        while (fin.read(reinterpret_cast<char*>(&r), sizeof(r))) {
            if (count >= MAX_BATCHES) break;
            batches[count] = makeObject(r.batchType);
            batches[count]->loadRecord(r);
            ++count;
        }
    } else if (bytes % static_cast<streamoff>(sizeof(LegacyBatchRecord)) == 0) {
        LegacyBatchRecord old;
        while (fin.read(reinterpret_cast<char*>(&old), sizeof(old))) {
            if (count >= MAX_BATCHES) break;
            batches[count] = new RegularBatch();
            batches[count]->loadLegacyRecord(old);
            ++count;
        }
    } else {
        cout << "Warning: batch.dat has an unknown record size. No records loaded.\n";
    }
    fin.close();
    return true;
}

bool saveAll(Batch *batches[], int count) {
    ofstream fout(DATA_FILE, ios::binary | ios::trunc);
    if (!fout) { cout << "Error: Unable to write data file.\n"; return false; }
    for (int i = 0; i < count; ++i) {
        BatchRecord r = batches[i]->makeRecord();
        fout.write(reinterpret_cast<const char*>(&r), sizeof(r));
    }
    fout.close();
    return true;
}

int findIndexByID(Batch *batches[], int count, int searchID) {
    for (int i = 0; i < count; ++i) {
        if (*batches[i] == RegularBatch(searchID, "", "", 0, 'M', 0.0f)) return i;
    }
    return -1;
}

bool readInt(const string &prompt, int &value) {
    cout << prompt;
    if (cin >> value) return true;
    cout << "Invalid input. Please enter a whole number.\n";
    cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n');
    return false;
}

void addBatch(Batch *batches[], int &count) {
    if (count >= MAX_BATCHES) { cout << "Batch storage is full.\n"; return; }
    Batch *b = new RegularBatch();
    cin >> *b;
    if (!cin) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); delete b; cout << "Invalid batch input.\n"; return; }
    if (b->getID() <= 0 || findIndexByID(batches, count, b->getID()) != -1) {
        cout << "Invalid or duplicate Batch ID. Record not added.\n";
        delete b; return;
    }
    // Recreate the correct derived object so virtual behaviour matches the selected type.
    Batch *typed = makeObject(b->getBatchType());
    BatchRecord rec = b->makeRecord(); typed->loadRecord(rec); delete b;
    batches[count++] = typed;
    if (saveAll(batches, count)) cout << "Batch added and saved successfully.\n";
}

void displayAll(Batch *batches[], int count) {
    if (count == 0) { cout << "No batch records found.\n"; return; }
    cout << "\n===== SAVED BATCH RECORDS =====\n";
    for (int i = 0; i < count; ++i) { cout << *batches[i] << "-------------------------\n"; }
}

void searchBatch(Batch *batches[], int count) {
    int idToFind;
    if (!readInt("Enter Batch ID to search: ", idToFind)) return;
    // seekg is used to position the input stream at the beginning before scanning records.
    ifstream fin(DATA_FILE, ios::binary);
    if (fin) fin.seekg(0, ios::beg);
    int index = findIndexByID(batches, count, idToFind);
    if (index == -1) cout << "Batch ID not found.\n";
    else { cout << "\nBatch Found:\n" << *batches[index]; }
}

void updateBatch(Batch *batches[], int &count) {
    int idToFind;
    if (!readInt("Enter Batch ID to update: ", idToFind)) return;
    int index = findIndexByID(batches, count, idToFind);
    if (index == -1) { cout << "Batch ID not found.\n"; return; }
    cout << "Current Record:\n" << *batches[index];
    char confirm;
    cout << "Confirm update? (Y/N): "; cin >> confirm;
    if (confirm != 'Y' && confirm != 'y') { cout << "Update cancelled.\n"; return; }
    Batch *replacement = new RegularBatch();
    cin >> *replacement;
    if (!cin) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); delete replacement; cout << "Invalid input; original record retained.\n"; return; }
    if (replacement->getID() != idToFind || replacement->getID() <= 0) {
        cout << "Batch ID cannot be changed during update. Original record retained.\n";
        delete replacement; return;
    }
    Batch *typed = makeObject(replacement->getBatchType());
    BatchRecord rec = replacement->makeRecord(); typed->loadRecord(rec); delete replacement;
    delete batches[index]; batches[index] = typed;
    saveAll(batches, count);
    cout << "Batch updated successfully.\n";
}

void deleteBatch(Batch *batches[], int &count) {
    int idToDelete;
    if (!readInt("Enter Batch ID to delete: ", idToDelete)) return;
    int index = findIndexByID(batches, count, idToDelete);
    if (index == -1) { cout << "Batch ID not found.\n"; return; }
    cout << "Record selected for deletion:\n" << *batches[index];
    char confirm;
    cout << "Are you sure you want to delete this batch? (Y/N): "; cin >> confirm;
    if (confirm != 'Y' && confirm != 'y') { cout << "Delete cancelled.\n"; return; }
    delete batches[index];
    for (int i = index; i < count - 1; ++i) batches[i] = batches[i + 1];
    --count;
    saveAll(batches, count);
    cout << "Batch deleted successfully.\n";
}

int main() {
    Batch *batches[MAX_BATCHES];
    int count = 0;
    loadAll(batches, count);
    int choice;
    do {
        cout << "\n===== BAKERY PRODUCTION BATCH SCHEDULER - CA3 =====\n"
             << "1. Add Batch\n2. Display All Batches\n3. Search Batch\n"
             << "4. Update Batch\n5. Delete Batch\n6. Show Object Count\n7. Exit\n";
        if (!readInt("Enter Your Choice: ", choice)) continue;
        switch (choice) {
            case 1: addBatch(batches, count); break;
            case 2: displayAll(batches, count); break;
            case 3: searchBatch(batches, count); break;
            case 4: updateBatch(batches, count); break;
            case 5: deleteBatch(batches, count); break;
            case 6: cout << "Currently loaded Batch objects: " << Batch::getCount() << "\n"; break;
            case 7: cout << "Thank You for Using Bakery Scheduler!\n"; break;
            default: cout << "Invalid choice. Please select 1 to 7.\n";
        }
    } while (choice != 7);
    clearObjects(batches, count);
    return 0;
}
