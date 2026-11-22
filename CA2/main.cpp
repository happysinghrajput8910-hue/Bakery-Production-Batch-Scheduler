#include <iostream>
#include <string>
#include <fstream>
#include <limits>
using namespace std;

// Fixed-size binary record
struct BatchRecord
{
    int id;
    char name[40];
    char item[40];
    int qty;
    char shift[20];
    float price;
};

// Copy string into fixed-size character array
void copyText(char destination[], const string &source, int size)
{
    int i;

    for (i = 0; i < size - 1 && i < source.length(); i++)
    {
        destination[i] = source[i];
    }

    destination[i] = '\0';
}

class Batch
{
private:
    int id;
    string name;
    string item;
    int qty;
    string shift;
    float price;

    static int cnt;

public:

    // Default Constructor
    Batch()
    {
        id = 0;
        name = "";
        item = "";
        qty = 0;
        shift = "";
        price = 0;
    }

    // Parameterized Constructor
    Batch(int i, string n, string it, int q,
          string s, float p)
    {
        id = i;
        name = n;
        item = it;
        qty = q;
        shift = s;
        price = p;

        cnt++;
    }

    // Copy Constructor
    Batch(const Batch &b)
    {
        id = b.id;
        name = b.name;
        item = b.item;
        qty = b.qty;
        shift = b.shift;
        price = b.price;
    }

    // Destructor
    ~Batch()
    {
    }

    // Get Batch ID
    int getID() const
    {
        return id;
    }

    // Convert object into fixed-size record
    BatchRecord makeRecord() const
    {
        BatchRecord r = {};

        r.id = id;
        copyText(r.name, name, 40);
        copyText(r.item, item, 40);
        r.qty = qty;
        copyText(r.shift, shift, 20);
        r.price = price;

        return r;
    }

    // Load data from binary record
    void loadRecord(const BatchRecord &r)
    {
        id = r.id;
        name = r.name;
        item = r.item;
        qty = r.qty;
        shift = r.shift;
        price = r.price;
    }

    // Display Batch
    inline void show() const
    {
        cout << "\nBatch ID: " << id;
        cout << "\nBatch Name: " << name;
        cout << "\nBakery Item: " << item;
        cout << "\nQuantity: " << qty;
        cout << "\nShift: " << shift;
        cout << "\nPrice: " << price;
        cout << "\n-------------------------\n";
    }

    // Static Function
    static int getCount()
    {
        return cnt;
    }

    friend void showCount();
};

int Batch::cnt = 0;

// Friend Function
void showCount()
{
    cout << "\nParameterized Batch Objects Created: "
         << Batch::cnt << endl;
}

// Find record position using seekg
long findRecordIndex(fstream &file, int searchID)
{
    BatchRecord r;
    long index = 0;

    file.clear();
    file.seekg(0, ios::beg);

    while (file.read(reinterpret_cast<char*>(&r), sizeof(r)))
    {
        if (r.id == searchID)
        {
            return index;
        }

        index++;
    }

    file.clear();
    return -1;
}

// Read new Batch details
Batch readNewBatch()
{
    int id, qty;
    float price;
    string name, item, shift;

    cout << "\nEnter Batch ID: ";
    cin >> id;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    cout << "Enter Batch Name: ";
    getline(cin, name);

    cout << "Enter Bakery Item: ";
    getline(cin, item);

    cout << "Enter Quantity: ";
    cin >> qty;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    cout << "Enter Shift: ";
    getline(cin, shift);

    cout << "Enter Price: ";
    cin >> price;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    return Batch(id, name, item, qty, shift, price);
}

// Add Batch to binary file
void addBatch(fstream &file)
{
    Batch b = readNewBatch();

    if (b.getID() <= 0)
    {
        cout << "\nInvalid Batch ID!\n";
        return;
    }

    if (b.makeRecord().qty <= 0 || b.makeRecord().price < 0)
    {
        cout << "\nInvalid Quantity or Price!\n";
        return;
    }

    if (findRecordIndex(file, b.getID()) != -1)
    {
        cout << "\nDuplicate Batch ID Not Allowed!\n";
        return;
    }

    BatchRecord r = b.makeRecord();

    file.clear();
    file.seekp(0, ios::end);

    file.write(reinterpret_cast<char*>(&r), sizeof(r));
    file.flush();

    cout << "\nBatch Saved Successfully!\n";
}

// Display all saved batches
void displayBatches(fstream &file)
{
    BatchRecord r;
    int count = 0;

    file.clear();
    file.seekg(0, ios::beg);

    cout << "\n===== SAVED BATCH RECORDS =====\n";

    while (file.read(reinterpret_cast<char*>(&r), sizeof(r)))
    {
        Batch b;
        b.loadRecord(r);

        b.show();
        count++;
    }

    file.clear();

    if (count == 0)
    {
        cout << "\nNo Batch Records Found!\n";
    }
}

// Search Batch using seekg
void searchBatch(fstream &file)
{
    int searchID;
    BatchRecord r;

    cout << "\nEnter Batch ID to Search: ";
    cin >> searchID;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    long index = findRecordIndex(file, searchID);

    if (index == -1)
    {
        cout << "\nBatch Not Found!\n";
        return;
    }

    file.clear();

    file.seekg(index * sizeof(BatchRecord), ios::beg);

    if (file.read(reinterpret_cast<char*>(&r), sizeof(r)))
    {
        Batch b;
        b.loadRecord(r);

        // Demonstrating Copy Constructor
        Batch copy(b);

        cout << "\nBatch Found Successfully!\n";
        copy.show();
    }

    file.clear();
}

// Update Batch using seekp
void updateBatch(fstream &file)
{
    int searchID;

    cout << "\nEnter Batch ID to Update: ";
    cin >> searchID;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    long index = findRecordIndex(file, searchID);

    if (index == -1)
    {
        cout << "\nBatch Not Found!\n";
        return;
    }

    string name, item, shift;
    int qty;
    float price;

    cout << "\nEnter New Batch Name: ";
    getline(cin, name);

    cout << "Enter New Bakery Item: ";
    getline(cin, item);

    cout << "Enter New Quantity: ";
    cin >> qty;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    cout << "Enter New Shift: ";
    getline(cin, shift);

    cout << "Enter New Price: ";
    cin >> price;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    if (qty <= 0 || price < 0)
    {
        cout << "\nInvalid Quantity or Price!\n";
        return;
    }

    Batch updated(searchID, name, item, qty, shift, price);

    BatchRecord r = updated.makeRecord();

    file.clear();

    file.seekp(index * sizeof(BatchRecord), ios::beg);

    file.write(reinterpret_cast<char*>(&r), sizeof(r));
    file.flush();

    cout << "\nBatch Updated Successfully!\n";
}

int main()
{
    fstream file;

    // Open existing file or create new file
    file.open("batch.dat", ios::in | ios::out | ios::binary);

    if (!file)
    {
        file.clear();

        ofstream createFile("batch.dat", ios::out | ios::binary);
        createFile.close();

        file.open("batch.dat", ios::in | ios::out | ios::binary);
    }

    if (!file)
    {
        cout << "\nUnable to Open Batch File!\n";
        return 1;
    }

    int choice;

    do
    {
        cout << "\n===== BAKERY PRODUCTION BATCH SCHEDULER =====";
        cout << "\n1. Add Batch";
        cout << "\n2. Display All Batches";
        cout << "\n3. Search Batch";
        cout << "\n4. Update Batch";
        cout << "\n5. Show Object Count";
        cout << "\n6. Exit";

        cout << "\nEnter Your Choice: ";
        cin >> choice;
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        switch (choice)
        {
        case 1:
            addBatch(file);
            break;

        case 2:
            displayBatches(file);
            break;

        case 3:
            searchBatch(file);
            break;

        case 4:
            updateBatch(file);
            break;

        case 5:
            showCount();
            break;

        case 6:
            cout << "\nThank You for Using Bakery Scheduler!\n";
            break;

        default:
            cout << "\nInvalid Choice! Try Again.\n";
        }

    } while (choice != 6);

    file.close();

    return 0;
}
