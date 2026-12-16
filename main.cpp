#include "catalog.h"

#include <exception>
#include <iostream>
#include <limits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX 1
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

using namespace std;

string trim(const string& text) {
    const string::size_type first = text.find_first_not_of(" \r\n\t");
    if (first == string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \r\n\t") - first + 1);
}

// русские буквы занимают два байта в utf-8, диапазоны ниже соответствуют а–п и р–я
string lower(string text) {
    for (size_t i = 0; i < text.size(); ++i) {
        char& first = text[i];
        if (first >= 'A' && first <= 'Z') first += 'a' - 'A';
        if (first != '\xD0' || i + 1 == text.size()) continue;

        char& second = text[i + 1];
        const unsigned char byte = static_cast<unsigned char>(second);
        if (byte >= 0x90 && byte <= 0x9F) {
            second = static_cast<char>(byte + 0x20);
        } else if (byte == 0x81 || (byte >= 0xA0 && byte <= 0xAF)) {
            // у «ё» пара байтов особая, поэтому обрабатываем её отдельно от диапазона
            first = '\xD1';
            second = byte == 0x81 ? '\x91' : static_cast<char>(byte - 0x20);
        }
    }
    return text;
}

bool validUtf8(const string& text) {
    size_t i = 0;
    while (i < text.size()) {
        const unsigned char lead = text[i++];
        if (lead < 0x80) continue;
        if (lead < 0xC2 || lead > 0xF4) return false;
        const size_t count = lead < 0xE0 ? 1 : lead < 0xF0 ? 2 : 3;
        if (text.size() - i < count) return false;
        // Исключаем избыточные кодировки, суррогаты UTF-16 и коды выше U+10FFFF.
        const unsigned char second = text[i];
        if ((lead == 0xE0 && second < 0xA0) || (lead == 0xED && second > 0x9F)
            || (lead == 0xF0 && second < 0x90) || (lead == 0xF4 && second > 0x8F)) return false;
        for (size_t j = 0; j < count; ++j)
            if ((text[i++] & 0xC0) != 0x80) return false;
    }
    return true;
}

bool validText(const string& text) {
    for (unsigned char c : text)
        if ((c < 32 && c != '\t') || c == 127) return false;
    return validUtf8(text);
}

namespace {

bool readInputLine(string& text) {
#ifdef _WIN32
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(input, &mode)) {
        // Собираем строку целиком: граница буфера может разделить суррогатную пару.
        wstring line;
        wchar_t buffer[256];
        DWORD count;
        do {
            if (!ReadConsoleW(input, buffer, sizeof buffer / sizeof buffer[0], &count, nullptr) || count == 0)
                throw EndOfInput{};
            line.append(buffer, count);
        } while (line.back() != L'\n');
        if (line.front() == L'\x1A') throw EndOfInput{};
        line.pop_back();
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        text.clear();
        if (line.empty()) return true;
        if (line.size() > static_cast<size_t>(numeric_limits<int>::max())) return false;
        const int length = static_cast<int>(line.size());
        const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, line.data(), length,
                                              nullptr, 0, nullptr, nullptr);
        if (!bytes) return false;
        text.resize(bytes);
        return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, line.data(), length,
                                   text.data(), bytes, nullptr, nullptr) == bytes;
    }
#endif
    // Для файла или канала стандартный ввод уже содержит байты UTF-8.
    if (!getline(cin, text)) throw EndOfInput{};
    if (!text.empty() && text.back() == '\r') text.pop_back();
    return true;
}

}  // namespace

string ask(const string& prompt, bool required, bool trimInput) {
    string text;
    bool valid;
    do {
        cout << prompt << flush;
        valid = readInputLine(text) && validText(text) && (!required || !trim(text).empty());
        if (!valid) cout << "Введите корректный текст.\n";
    } while (!valid);
    return trimInput ? trim(text) : text;
}

string readOptionalText(const string& prompt) {
    string text;
    do {
        text = ask(prompt);
        if (text.empty()) cout << "Введите текст или 0.\n";
    } while (text.empty());
    return text == "0" ? "" : text;
}

int readInt(const string& prompt, int min, int max) {
    int value;
    bool valid;
    do {
        valid = parseNumber(ask(prompt), value) && value >= min && value <= max;
        if (!valid) cout << "Введите целое число от " << min << " до " << max << ".\n";
    } while (!valid);
    return value;
}

bool parseRatingNumber(string text, double& value) {
    for (char& c : text) if (c == ',') c = '.';
    const string::size_type dot = text.find('.');
    const bool validFormat = text.find_first_not_of("0123456789.") == string::npos
        && (dot == string::npos || (dot > 0 && dot + 2 == text.size()));
    return validFormat && parseNumber(text, value) && value >= 0 && value <= 10;
}

double readRating(const string& prompt, double min) {
    double value;
    bool valid;
    do {
        const string text = ask(prompt);
        if (text == "0") return -1;
        valid = parseRatingNumber(text, value) && value >= min;
        if (!valid)
            cout << "Введите число от " << min << " до 10 с точностью до десятых или 0, чтобы пропустить.\n";
    } while (!valid);
    return value;
}

// нижняя граница нужна для конца диапазона, верхняя ограничивает дату уже состоявшейся премьеры
string readDate(const string& prompt, const string& limit, bool upperLimit) {
    string date;
    bool valid;
    do {
        date = ask(prompt);
        if (date == "0") return {};
        valid = validDate(date);
        if (valid && !limit.empty()) {
            const int order = compareDates(date, limit);
            valid = upperLimit ? order <= 0 : order >= 0;
        }
        if (!valid) {
            cout << "Введите существующую дату ДД-ММ-ГГГГ";
            if (!limit.empty()) cout << (upperLimit ? " не позже " : " не раньше ") << limit;
            cout << " или 0, чтобы пропустить.\n";
        }
    } while (!valid);
    return date;
}

int choose(const char* prompt, const char* const labels[], int count) {
    // нулевой указатель скрывает пункт и запрещает его выбрать, сохраняя номера остальных
    for (int i = 0; i < count; ++i)
        if (labels[i]) cout << i << " — " << labels[i] << '\n';
    int value;
    bool valid;
    do {
        valid = parseNumber(ask(prompt), value) && value >= 0 && value < count && labels[value];
        if (!valid) cout << "Выберите один из показанных вариантов.\n";
    } while (!valid);
    return value;
}

namespace {

// склонение по последней цифре имеет исключение для чисел, оканчивающихся на 11–14
const char* recordWord(int count) {
    const int lastTwo = count % 100;
    if (lastTwo >= 11 && lastTwo <= 14) return "записей";
    const int last = count % 10;
    if (last == 1) return "запись";
    if (last >= 2 && last <= 4) return "записи";
    return "записей";
}

}  // namespace

void configureConsole() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
}

void showInstructions() {
    cout << "Добро пожаловать в каталог кинопроизведений!\n\n"
         << "вам будет представлено меню, где:\n"
         << "1–5 — добавить, найти, изменить, удалить или показать записи\n"
         << "6 — сортировать каталог (нужно минимум две записи), 9 — фильтровать\n"
         << "7 — сохранить каталог в .txt, 8 — загрузить файл (например, example_catalog.txt)\n"
         << "0 — выход. После каждой команды и каждого поля нажимайте Enter.\n\n"
         << "Формат ввода и ограничения\n"
         << "ID — уникальное целое число от 1 до 2147483647. При добавлении 0 вместо ID отменяет ввод.\n"
         << "Тип — 1 для фильма, 2 для сериала, 3 для короткометражного фильма.\n"
         << "Жанр и режиссёр — текст. Длительность — целое число минут (например, 95).\n"
         << "Возрастной рейтинг — номер из подсказки. Для неизвестного рейтинга введите 0.\n"
         << "Дата — ДД-ММ-ГГГГ, например 07-03-2025. У вышедшей записи дата не может быть будущей.\n"
         << "Если плановая дата прошла, уточните её или подтвердите выход.\n"
         << "IMDb — от 0 до 10, до одного знака после запятой или точки (8,5 или 8.5).\n"
         << "IMDb можно заполнить после выхода. 0 — без оценки, 0,0 — оценка ноль.\n"
         << "Для других необязательных полей введите 0, когда это указано в подсказке.\n"
         << "Имя файла должно быть без символов < > : \" / \\ | ? * и без точки или пробела в конце.\n"
         << "Служебные имена Windows запрещены даже с расширением (например, CON.txt).\n"
         << "Это CON, PRN, AUX, NUL, COM1–COM9, LPT1–LPT9, COM¹–COM³ и LPT¹–LPT³.\n"
         << "При сохранении и загрузке расширение .txt добавляется автоматически.\n";
}

void pauseMenu(bool startup = false) {
    const char* prompt = startup ? "\nНажмите Enter, чтобы открыть меню: "
                                 : "\nНажмите Enter, чтобы вернуться в меню: ";
    while (!ask(prompt, false, false).empty() && startup)
        cout << "Оставьте строку пустой и нажмите Enter.\n";
    // пропускаем очистку экрана при перенаправлении вывода
#ifdef _WIN32
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (!GetConsoleMode(output, &mode) ||
        !SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) return;
#else
    if (!isatty(STDOUT_FILENO)) return;
#endif
    cout << "\x1b[2J\x1b[3J\x1b[H" << flush;
}

int readMenu(int count) {
    const char* labels[] = {"Выход", "Добавить", "Найти", "Редактировать", "Удалить по ID",
                            "Показать всё", "Сортировать", "Сохранить в файл", "Загрузить файл",
                            "Фильтровать"};
    cout << "Каталог фильмов, сериалов и короткометражных фильмов\n\n"
         << "Каталог: " << count << ' ' << recordWord(count) << '\n';
    for (int i = 0; i <= 9; ++i) cout << i << " — " << labels[i] << '\n';
    const string input = ask("Выбор: ");
    if (input.size() != 1 || input[0] < '0' || input[0] > '9') return -1;
    return input[0] - '0';
}

namespace {

bool confirmReplace(const List& list, bool& dirty) {
    if (!dirty) return true;
    const int action = readInt(
        "Есть несохранённые изменения (1 — сохранить, 2 — продолжить без сохранения, 0 — отменить): ", 0, 2);
    if (action == 2) {
        // если загрузка не удастся, в текущем каталоге останутся несохранённые изменения
        return true;
    }
    if (action == 1 && save(list)) {
        dirty = false;
        return true;
    }
    cout << "Действие отменено. Каталог не изменён.\n";
    return false;
}

}  // namespace

int main() {
    configureConsole();
    List list;
    bool dirty = false;  // изменения ещё не записаны в файл
    try {
        showInstructions();
        pauseMenu(true);

        bool finished = false;
        do {
            const string currentDate = today();
            if (currentDate.empty()) { cerr << "Не удалось определить текущую дату.\n"; return 1; }
            const int count = list.count;
            const int command = readMenu(count);
            if (command < 0) {
                cout << "Введите одну цифру от 0 до 9.\n";
            } else if (command == 0) {
                finished = confirmReplace(list, dirty);
            } else if (count == 0 && ((command >= 2 && command <= 6) || command == 9)) {
                cout << "Каталог пуст. Сначала добавьте или загрузите записи.\n";
            } else if (command == 6 && count == 1) {
                cout << "Для сортировки нужно минимум две записи.\n";
            } else {
                switch (command) {
                case 1: if (add(list, currentDate)) dirty = true; break;
                case 2: search(list); break;
                case 3: if (edit(list, currentDate)) dirty = true; break;
                case 4: if (removeRecord(list)) dirty = true; break;
                case 5: printRecords(list); break;
                case 6: if (sortCatalog(list)) dirty = true; break;
                case 7: if (save(list)) dirty = false; break;
                case 8:
                    if (confirmReplace(list, dirty) && load(list, currentDate)) dirty = false;
                    break;
                case 9: filterCatalog(list); break;
                }
            }
            if (!finished) pauseMenu();
        } while (!finished);
    } catch (const EndOfInput&) {
        cout << "\nВвод завершён.\n";
        if (dirty) {
            cerr << "Ввод прерван. Несохранённые изменения в файл не записаны.\n";
            return 1;
        }
    } catch (const exception& error) {
        cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }
}
