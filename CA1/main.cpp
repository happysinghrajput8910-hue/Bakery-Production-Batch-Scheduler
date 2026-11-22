#include <iostream>
#include <string>
using namespace std;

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

    void setData()
    {
        cout << "\nEnter Batch ID: ";
        cin >> id;

        cin.ignore();

        cout << "Enter Batch Name: ";
        getline(cin, name);

        cout << "Enter Bakery Item: ";
        getline(cin, item);

        cout << "Enter Quantity: ";
        cin >> qty;

        cin.ignore();

        cout << "Enter Shift: ";
        getline(cin, shift);

        cout << "Enter Price: ";
        cin >> price;

        cnt++;
    }

    int getID()
    {
        return id;
    }

    inline void show()
    {
        cout << "\nBatch ID: " << id;
        cout << "\nBatch Name: " << name;
        cout << "\nBakery Item: " << item;
        cout << "\nQuantity: " << qty;
        cout << "\nShift: " << shift;
        cout << "\nPrice: " << price;
        cout << "\n-------------------------\n";
    }

    static int getCount()
    {
        return cnt;
    }

    friend void showCount();
};

int Batch::cnt = 0;

void showCount()
{
    cout << "\nTotal Batches: " << Batch::cnt << endl;
}

int main()
{
    Batch arr[50];
    Batch *ptr = arr;

    int choice, n = 0;
    int searchID, found;

    do
    {
        cout << "\n===== BAKERY PRODUCTION BATCH SCHEDULER =====";
        cout << "\n1. Add Batch";
        cout << "\n2. Display All Batches";
        cout << "\n3. Search Batch";
        cout << "\n4. Show Total Batches";
        cout << "\n5. Exit";

        cout << "\nEnter your choice: ";
        cin >> choice;

        switch (choice)
        {
        case 1:

            if (n < 50)
            {
                ptr[n].setData();
                n++;
                cout << "\nBatch Added Successfully!\n";
            }
            else
            {
                cout << "\nBatch Storage is Full!\n";
            }
            break;

        case 2:

            if (n == 0)
            {
                cout << "\nNo Batch Records Found!\n";
            }
            else
            {
                for (int i = 0; i < n; i++)
                {
                    ptr[i].show();
                }
            }
            break;

        case 3:

            cout << "\nEnter Batch ID to Search: ";
            cin >> searchID;

            found = 0;

            for (int i = 0; i < n; i++)
            {
                if (ptr[i].getID() == searchID)
                {
                    ptr[i].show();
                    found = 1;
                    break;
                }
            }

            if (found == 0)
            {
                cout << "\nBatch Not Found!\n";
            }
            break;

        case 4:

            showCount();
            break;

        case 5:

            cout << "\nThank You for Using Bakery Scheduler!\n";
            break;

        default:

            cout << "\nInvalid Choice! Try Again.\n";
        }

    } while (choice != 5);

    return 0;
}
