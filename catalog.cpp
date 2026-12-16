#include "catalog.h"

#include <ctime>
#include <iostream>
#include <utility>

using namespace std;

List::~List() {
    while (last) erase(last);
}

Node* List::find(int id) const {
    for (Node* p = first; p; p = p->next)
        if (p->record.id == id) return p;
    return nullptr;
}

void List::append(const Record& record) {
    Node* p = new Node{record, last, nullptr};
    if (last) last->next = p;
    else first = p;
    last = p;
    ++count;
}
// у крайних узлов нет одного из соседей, поэтому обновляем границы списка
void List::erase(Node* p) {
    if (p->prev) p->prev->next = p->next;
    else first = p->next;
    if (p->next) p->next->prev = p->prev;
    else last = p->prev;
    delete p;
    --count;
}
void List::swapWith(List& other) noexcept {
    std::swap(first, other.first);
    std::swap(last, other.last);
    std::swap(count, other.count);
}

const char* const types[] = {"", "Фильм", "Сериал", "Короткометражный фильм"};
const char* const ages[] = {"Неизвестно", "0+", "6+", "12+", "16+", "18+"};
const char* const statuses[] = {"Неизвестно", "Анонсирован", "В производстве",
                          "Вышел", "Отменён до выхода"};
const string missingValue = "нет данных";

string today() {
    const time_t now = time(nullptr);
    const tm* local = localtime(&now);
    char date[11]{};
    if (local) strftime(date, sizeof date, "%d-%m-%Y", local);
    return date;
}

// сравнение строк дд-мм-гггг начинаем с года, затем проверяем месяц и день
int compareDates(const string& a, const string& b) {
    if (a.empty() || b.empty()) return a.compare(b);
    const int year = a.compare(6, 4, b, 6, 4);
    if (year != 0) return year;
    const int month = a.compare(3, 2, b, 3, 2);
    return month != 0 ? month : a.compare(0, 2, b, 0, 2);
}

bool allowsStatus(const Record& r, int status, const string& currentDate) {
    if (status < StatusUnknown || status > Cancelled) return false;
    if (status == Released) return compareDates(r.premiere, currentDate) <= 0;
    if (r.rating != -1) return false;
    return status != Cancelled || r.premiere.empty();
}

// Просрочка требует уточнения при вводе нового плана, но не мешает хранить прежний.
bool overduePlan(const Record& r, int status, const string& currentDate) {
    return status != Released && status != Cancelled && !r.premiere.empty()
        && compareDates(r.premiere, currentDate) < 0;
}

bool validDate(const string& text) {
    if (text.size() != 10 || text[2] != '-' || text[5] != '-') return false;
    for (size_t i = 0; i < text.size(); ++i)
        if (i != 2 && i != 5 && (text[i] < '0' || text[i] > '9')) return false;
    const int day = stoi(text.substr(0, 2));
    const int month = stoi(text.substr(3, 2));
    const int year = stoi(text.substr(6, 4));
    if (year == 0 || month < 1 || month > 12) return false;
    const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day >= 1 && day <= days[month - 1] + (month == 2 && leap);
}

void printRecord(const Record& r) {
    cout << "\nID: " << r.id << " | " << types[r.type] << " | " << r.title << "\nIMDb: ";
    if (r.rating >= 0) cout << r.rating;
    else cout << missingValue;
    cout << " | Жанр: " << (r.genre.empty() ? missingValue : r.genre)
         << (r.status != Released && !r.premiere.empty() ? "\nПлановая премьера: " : "\nПремьера: ")
         << (r.premiere.empty() ? missingValue : r.premiere) << " | Длительность: ";
    if (r.minutes) cout << r.minutes << " мин.";
    else cout << missingValue;
    cout << "\nРежиссёр: " << (r.director.empty() ? missingValue : r.director)
         << " | Возраст: " << ages[r.age] << " | Статус: " << statuses[r.status] << '\n';
}

namespace {

constexpr char typePrompt[] = "Тип (1 — фильм, 2 — сериал, 3 — короткометражный фильм): ";
constexpr char agePrompt[] = "Возраст (0 — неизвестно, 1 — 0+, 2 — 6+, 3 — 12+, 4 — 16+, 5 — 18+): ";
constexpr char datePrompt[] = "Премьера ДД-ММ-ГГГГ (например 16-07-2010, 0 — нет даты): ";

bool sameRecord(const Record& a, const Record& b) {
    return a.id == b.id && a.type == b.type && a.age == b.age && a.status == b.status
        && a.title == b.title && a.genre == b.genre && a.premiere == b.premiere && a.director == b.director
        && a.rating == b.rating && a.minutes == b.minutes;
}

int readId(const List& list, int oldId = 0) {
    int id;
    bool taken;
    do {
        id = oldId == 0 ? readInt("ID новой записи (0 — отмена): ", 0, 2147483647)
                        : readInt("ID (уникальное положительное целое, например 15): ", 1, 2147483647);
        taken = id != oldId && list.find(id) != nullptr;
        if (taken) cout << "Этот ID уже занят.\n";
    } while (taken);
    return id;
}

int readStatus(Record& r, const string& currentDate) {
    // пункт 5 меняет дату, после чего список допустимых статусов строится заново
    const int CorrectDate = 5;
    int status;
    do {
        const char* labels[6]{};
        for (int i = StatusUnknown; i <= Cancelled; ++i)
            if (allowsStatus(r, i, currentDate) && !overduePlan(r, i, currentDate)) labels[i] = statuses[i];
        if (!labels[StatusUnknown] && r.rating < 0) {
            cout << "Плановая дата прошла. Подтвердите выход или уточните дату.\n";
            labels[CorrectDate] = "уточнить дату премьеры";
        }
        cout << "Статус:\n";
        status = choose("Выбор статуса: ", labels, 6);
        if (status == CorrectDate) r.premiere = readDate(datePrompt);
    } while (status == CorrectDate);
    return status;
}

Node* selectRecord(const List& list, const char* prompt) {
    const string question = string(prompt) + " (0 — отмена): ";
    Node* node;
    do {
        const int id = readInt(question, 0, 2147483647);
        if (id == 0) return nullptr;
        node = list.find(id);
        if (!node) cout << "Запись не найдена. Проверьте ID и попробуйте снова.\n";
    } while (!node);
    return node;
}

}  // namespace

bool add(List& list, const string& currentDate) {
    cout << "\nДобавление записи. Вводите каждое поле отдельной строкой.\n";
    Record r;
    r.id = readId(list);
    if (r.id == 0) {
        cout << "Добавление отменено.\n";
        return false;
    }
    r.type = readInt(typePrompt, 1, 3);
    r.title = ask("Название (обязательно, например Начало): ", true);
    r.genre = readOptionalText("Жанр (например Фантастика, 0 — нет данных): ");
    r.premiere = readDate(datePrompt);
    r.minutes = readInt("Длительность в целых минутах (например 148, 0 — нет данных): ", 0, 2147483647);
    r.director = readOptionalText("Режиссёр (например Кристофер Нолан, 0 — нет данных): ");
    r.age = readInt(agePrompt, 0, 5);
    r.status = readStatus(r, currentDate);
    if (r.status == Released)
        r.rating = readRating("IMDb от 0 до 10 (например 8,8, 0 — нет оценки, 0,0 — нулевая оценка): ");
    else cout << "Оценку IMDb можно указать после выхода.\n";
    list.append(r);
    cout << "Запись добавлена.\n";
    return true;
}

bool removeRecord(List& list) {
    Node* node = selectRecord(list, "ID удаляемой записи");
    if (!node) return false;
    list.erase(node);
    cout << "Запись удалена.\n";
    return true;
}

void search(const List& list) {
    bool hasDirector = false;
    for (const Node* p = list.first; p && !hasDirector; p = p->next)
        hasDirector = !trim(p->record.director).empty();
    const char* labels[] = {"вернуться в меню", "ID", "название", hasDirector ? "режиссёр" : nullptr};
    const int mode = choose("Выбор поиска: ", labels, 4);
    if (mode == 0) return;
    if (mode == 1) {
        if (const Node* p = selectRecord(list, "ID записи")) printRecord(p->record);
        return;
    }
    do {
        const string query = lower(ask(mode == 2 ? "Название или его часть (например Начало): "
                                                 : "Имя или его часть (например Нолан): ", true));
        int found = 0;
        for (const Node* p = list.first; p; p = p->next) {
            const string& field = mode == 2 ? p->record.title : p->record.director;
            if (lower(field).find(query) != string::npos) {
                printRecord(p->record);
                ++found;
            }
        }
        if (found) {
            cout << "Найдено: " << found << '\n';
            return;
        }
        cout << "Ничего не найдено. Проверьте запрос.\n";
    } while (readInt(retryPrompt, 0, 1) == 1);
}

bool edit(List& list, const string& currentDate) {
    Node* node = selectRecord(list, "ID редактируемой записи");
    if (!node) return false;
    // правки остаются в черновике до подтверждения, поэтому отмена не затрагивает узел
    Record r = node->record;
    int field;
    do {
        printRecord(r);
        const bool released = r.status == Released;
        const bool samePlan = r.status == node->record.status && r.premiere == node->record.premiere;
        const bool overdue = overduePlan(r, r.status, currentDate);
        const bool statusValid = allowsStatus(r, r.status, currentDate) && (!overdue || samePlan);
        // если поля противоречат друг другу, сохранять черновик пока нельзя
        const char* labels[] = {
            statusValid ? "сохранить изменения" : nullptr, "ID", "тип", "название", released ? "IMDb" : nullptr, "жанр",
            r.status != Cancelled ? "премьера" : nullptr, "длительность", "режиссёр", "возраст",
            r.rating < 0 ? (released ? "исправить статус выхода" : "статус") : nullptr, "отменить"
        };
        if (overdue) cout << reviewMessage;
        if (r.rating >= 0) cout << "Чтобы исправить статус, сначала удалите оценку IMDb.\n";
        cout << "\nИзменить:\n";
        field = choose("Выбор поля: ", labels, 12);
        switch (field) {
        case 0:
        case 11: break;
        case 1: r.id = readId(list, node->record.id); break;
        case 2: r.type = readInt(typePrompt, 1, 3); break;
        case 3: r.title = ask("Новое название (обязательно, например Начало): ", true); break;
        case 4: r.rating = readRating("IMDb от 0 до 10 (0 — удалить, 0,0 — нулевая оценка): "); break;
        case 5: r.genre = readOptionalText("Жанр (например Фантастика, 0 — удалить): "); break;
        case 6: {
            const string max = r.status == Released ? currentDate : "";
            string prompt = "Премьера ДД-ММ-ГГГГ";
            if (!max.empty()) {
                cout << "Чтобы указать будущую дату, сначала исправьте статус «Вышел».\n";
                prompt += " (не позже " + max + ")";
            }
            r.premiere = readDate(prompt + " (например 16-07-2010, 0 — удалить): ", max, true);
            break;
        }
        case 7: r.minutes = readInt("Длительность в целых минутах (например 148, 0 — удалить): ", 0, 2147483647); break;
        case 8: r.director = readOptionalText("Режиссёр (например Кристофер Нолан, 0 — удалить): "); break;
        case 9: r.age = readInt(agePrompt, 0, 5); break;
        case 10: r.status = readStatus(r, currentDate); break;
        }
    } while (field != 0 && field != 11);

    if (field == 11) {
        cout << "Изменения отменены.\n";
        return false;
    }
    if (sameRecord(node->record, r)) {
        cout << "Изменений нет.\n";
        return false;
    }
    node->record = r;
    cout << "Изменения сохранены.\n";
    return true;
}

struct Filter {
    int type = 0, age = -1, status = -1;
    string genre, fromDate, toDate;
    double fromRating = -1, toRating = -1;

    bool matches(const Record& record) const;
};

namespace {

enum SortField { AnyField, TitleField, PremiereField, RatingField, MinutesField };
const char* const sortFields[] = {"", "название", "премьера", "IMDb", "длительность"};

bool hasField(const Record& r, SortField field) {
    if (field == PremiereField) return !r.premiere.empty();
    if (field == RatingField) return r.rating >= 0;
    if (field == MinutesField) return r.minutes > 0;
    return true;
}

string titleSortKey(const string& title) {
    const string text = lower(title);
    string key;
    for (size_t i = 0; i < text.size(); ++i) {
        // у «е» и «ё» общий префикс, маркер задаёт их порядок перед «ж»
        if (text.compare(i, 2, "е") == 0 || text.compare(i, 2, "ё") == 0) {
            key += text.compare(i, 2, "е") == 0 ? "е\x01" : "е\x02";
            ++i;
        } else {
            key += text[i];
        }
    }
    return key;
}

bool comesAfter(const Record& a, const Record& b, SortField field, bool ascending) {
    // проверяем пропуски до выбора направления, чтобы они всегда оставались в конце
    if (!hasField(b, field)) return false;
    if (!hasField(a, field)) return true;
    const Record& left = ascending ? a : b;
    const Record& right = ascending ? b : a;
    if (field == PremiereField) return compareDates(left.premiere, right.premiere) > 0;
    if (field == RatingField) return left.rating > right.rating;
    if (field == MinutesField) return left.minutes > right.minutes;
    return titleSortKey(left.title) > titleSortKey(right.title);
}

bool hasMatch(const List& list, const Filter& filter, SortField field = AnyField) {
    for (const Node* p = list.first; p; p = p->next)
        if (filter.matches(p->record) && hasField(p->record, field)) return true;
    return false;
}

enum Category { ByType, ByAge, ByStatus };
int filterOption(const List& list, const Filter& filter, Category category) {
    const char* captions[] = {"Тип", "Возраст", "Статус"};
    const char* const* values[] = {&types[1], ages, statuses};
    const int counts[] = {4, 7, 6};
    const int count = counts[category];
    // номер 0 пропускает условие, поэтому возраст и статус с кодом 0 показываем под номером 1
    const char* labels[7] = {"любой"};
    int options = 0, only = 0;
    for (const Node* p = list.first; p; p = p->next) {
        const Record& r = p->record;
        if (!filter.matches(r)) continue;
        const int index = category == ByType ? r.type : (category == ByAge ? r.age + 1 : r.status + 1);
        if (labels[index]) continue;
        labels[index] = values[category][index - 1];
        ++options;
        only = index;
    }
    // единственный доступный вариант уже выполняется для всех оставшихся записей
    if (options == 1) {
        cout << captions[category] << ": " << labels[only] << '\n';
        return only;
    }
    cout << captions[category] << ":\n";
    return choose("Выбор условия: ", labels, count);
}

Filter readFilter(const List& list) {
    Filter f;
    cout << "Условия объединяются по следующим признакам. Введите 0, чтобы пропустить условие.\n";
    f.type = filterOption(list, f, ByType);
    f.genre = lower(readOptionalText("Жанр целиком (например Драма, 0 — любой): "));
    if (!hasMatch(list, f)) return f;

    f.age = filterOption(list, f, ByAge) - 1;
    if (hasMatch(list, f, PremiereField)) {
        f.fromDate = readDate("Премьера от ДД-ММ-ГГГГ (например 01-01-2020, 0 — без границы): ");
        f.toDate = readDate("Премьера до ДД-ММ-ГГГГ (0 — без границы): ", f.fromDate);
    }
    if (!hasMatch(list, f)) return f;

    f.status = filterOption(list, f, ByStatus) - 1;
    if (hasMatch(list, f, RatingField)) {
        f.fromRating = readRating("IMDb от (0 — без границы, 0,0 — нулевая оценка): ");
        f.toRating = readRating("IMDb до (0 — без границы, 0,0 — нулевая оценка): ",
                                f.fromRating < 0 ? 0 : f.fromRating);
    }
    return f;
}

}  // namespace

bool Filter::matches(const Record& r) const {
    if (type && type != r.type) return false;
    if (age >= 0 && age != r.age) return false;
    if (status >= 0 && status != r.status) return false;
    if (!genre.empty() && genre != lower(trim(r.genre))) return false;

    // запись с неизвестной датой или оценкой подходит только без границ для этого поля
    if ((!fromDate.empty() || !toDate.empty()) && r.premiere.empty()) return false;
    if (!fromDate.empty() && compareDates(r.premiere, fromDate) < 0) return false;
    if (!toDate.empty() && compareDates(r.premiere, toDate) > 0) return false;
    if ((fromRating >= 0 || toRating >= 0) && r.rating < 0) return false;
    if (fromRating >= 0 && r.rating < fromRating) return false;
    return toRating < 0 || r.rating <= toRating;
}

int printRecords(const List& list, const Filter* filter) {
    int printed = 0;
    for (const Node* p = list.first; p; p = p->next) {
        if (!filter || filter->matches(p->record)) {
            printRecord(p->record);
            ++printed;
        }
    }
    return printed;
}

bool sortCatalog(List& list) {
    const char* labels[5]{};
    for (int i = TitleField; i <= MinutesField; ++i)
        if (hasMatch(list, {}, static_cast<SortField>(i))) labels[i] = sortFields[i];
    cout << "Поле сортировки:\n";
    const SortField field = static_cast<SortField>(choose("Выбор поля: ", labels, 5));
    const bool ascending = readInt("Порядок (1 — возрастание, 2 — убывание): ", 1, 2) == 1;

    // за последним обменом порядок уже верный, поэтому следующий проход короче
    bool changed = false;
    Node* end = list.last;
    while (end != list.first) {
        Node* lastSwap = list.first;
        for (Node* p = list.first; p != end; p = p->next) {
            if (comesAfter(p->record, p->next->record, field, ascending)) {
                swap(p->record, p->next->record);
                lastSwap = p;
                changed = true;
            }
        }
        end = lastSwap;
    }
    cout << "Каталог отсортирован.\n";
    printRecords(list);
    return changed;
}

void filterCatalog(const List& list) {
    do {
        const Filter filter = readFilter(list);
        const int found = printRecords(list, &filter);
        if (found) {
            cout << "Отобрано: " << found << " из " << list.count << '\n';
            return;
        }
        cout << "По заданным условиям ничего не найдено.\n";
    } while (readInt(retryPrompt, 0, 1) == 1);
}
