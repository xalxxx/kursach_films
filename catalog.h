#pragma once

#include <sstream>
#include <string>

using std::string;

enum Status { StatusUnknown, Announced, Production, Released, Cancelled };

struct Record {
    int id = 0, type = 1, age = 0, status = StatusUnknown;
    string title, genre, director;
    string premiere;    // дд-мм-гггг, пустая строка при неизвестной дате
    double rating = -1;  // -1 обозначает отсутствие оценки, поскольку 0 — допустимая оценка
    int minutes = 0;     // 0 обозначает неизвестную длительность
};

struct Node {
    Record record;
    Node* prev;
    Node* next;
};

struct List {
    Node* first = nullptr;
    Node* last = nullptr;
    int count = 0;

    List() = default;
    // копия указателей дала бы двум спискам владение одними узлами
    List(const List&) = delete;
    List& operator=(const List&) = delete;
    ~List();

    Node* find(int id) const;
    void append(const Record& record);
    void erase(Node* node);
    void swapWith(List& other) noexcept;
};

extern const char* const types[4];
extern const char* const ages[6];
extern const char* const statuses[5];
extern const string missingValue;
inline constexpr char reviewMessage[] = "Уточните плановую дату или подтвердите выход в поле «статус».\n";

string today();
bool validDate(const string& text);
int compareDates(const string& a, const string& b);
bool allowsStatus(const Record& record, int status, const string& currentDate);
bool overduePlan(const Record& record, int status, const string& currentDate);

struct EndOfInput {};

inline constexpr char retryPrompt[] = "1 — повторить, 0 — вернуться в меню: ";

string trim(const string& text);
string lower(string text);
bool validUtf8(const string& text);
bool validText(const string& text);

// после числа разрешены только пробельные символы, иначе «12abc» превратится в 12
template<class Number>
bool parseNumber(const string& text, Number& value) {
    std::istringstream input(text);
    if (!(input >> value)) return false;
    input >> std::ws;
    return input.eof();
}

bool parseRatingNumber(string text, double& value);
string ask(const string& prompt, bool required = false, bool trimInput = true);
string readOptionalText(const string& prompt);
int readInt(const string& prompt, int min, int max);
double readRating(const string& prompt, double min = 0);
string readDate(const string& prompt, const string& limit = "", bool upperLimit = false);
int choose(const char* prompt, const char* const labels[], int count);

bool add(List& list, const string& currentDate);
void search(const List& list);
bool edit(List& list, const string& currentDate);
bool removeRecord(List& list);

struct Filter;
int printRecords(const List& list, const Filter* filter = nullptr);
bool sortCatalog(List& list);
void filterCatalog(const List& list);

bool save(const List& list);
bool load(List& list, const string& currentDate);
