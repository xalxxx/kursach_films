#include "catalog.h"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>

using namespace std;

namespace {

enum FileField {
    FileId, FileType, FileTitle, FileRating, FileGenre, FileDate,
    FileMinutes, FileDirector, FileAge, FileStatus, FileFieldCount
};
const char* const fileLabels[FileFieldCount] = {
    "ID:", "Тип:", "Название:", "Оценка IMDb:", "Жанр:", "Дата премьеры:",
    "Длительность (мин):", "Режиссёр:", "Возрастное ограничение:", "Статус выхода:"
};
const string emptyCatalog = "Каталог пуст.";

template<class Value>
void writeField(ostream& out, FileField field, const Value& value, bool present = true) {
    out << fileLabels[field] << ' ';
    if (present) out << value;
    else out << missingValue;
    out << '\n';
}

void writeRecord(ostream& out, const Record& r) {
    // кавычки различают текст «нет данных» и отметку об отсутствующем поле
    writeField(out, FileId, r.id);
    writeField(out, FileType, types[r.type]);
    writeField(out, FileTitle, '"' + r.title + '"', !r.title.empty());
    writeField(out, FileRating, r.rating, r.rating >= 0);
    writeField(out, FileGenre, '"' + r.genre + '"', !r.genre.empty());
    writeField(out, FileDate, r.premiere, !r.premiere.empty());
    writeField(out, FileMinutes, r.minutes, r.minutes > 0);
    writeField(out, FileDirector, '"' + r.director + '"', !r.director.empty());
    writeField(out, FileAge, ages[r.age]);
    writeField(out, FileStatus, statuses[r.status]);
}

bool readFileText(const string& text, string& value) {
    if (text == missingValue) {
        value.clear();
        return true;
    }
    if (text.size() < 2 || text.front() != '"' || text.back() != '"') return false;

    // Только первая и последняя кавычки ограничивают поле.
    value = text.substr(1, text.size() - 2);
    return validText(value);
}

int findLabel(const string& value, const char* const labels[], int count) {
    for (int i = 0; i < count; ++i)
        if (value == labels[i]) return i;
    return -1;
}

bool readRecord(istream& in, string line, Record& r, const string& currentDate) {
    // чтение сверяет подписи с тем же порядком полей, по которому идёт запись
    string values[FileFieldCount];
    for (int i = 0; i < FileFieldCount; ++i) {
        if (i != FileId && !getline(in, line)) return false;
        if (!validUtf8(line)) return false;
        line = trim(line);
        const string label = fileLabels[i];
        if (line.compare(0, label.size(), label) != 0) return false;
        values[i] = trim(line.substr(label.size()));
    }
    if (!parseNumber(values[FileId], r.id) || r.id <= 0
        || !readFileText(values[FileTitle], r.title) || trim(r.title).empty()
        || !readFileText(values[FileGenre], r.genre)
        || !readFileText(values[FileDirector], r.director))
        return false;
    r.type = findLabel(values[FileType], types, 4);
    r.age = findLabel(values[FileAge], ages, 6);
    r.status = findLabel(values[FileStatus], statuses, 5);
    if (r.type <= 0 || r.age < 0) return false;
    if (values[FileRating] != missingValue && !parseRatingNumber(values[FileRating], r.rating)) return false;
    if (values[FileMinutes] != missingValue &&
        (!parseNumber(values[FileMinutes], r.minutes) || r.minutes <= 0)) return false;
    if (values[FileDate] != missingValue) {
        if (!validDate(values[FileDate])) return false;
        r.premiere = values[FileDate];
    }
    return allowsStatus(r, r.status, currentDate);
}

}  // namespace

void writeCatalog(ostream& out, const List& list) {
    out << fixed << setprecision(1);
    if (!list.first) out << emptyCatalog << '\n';
    for (const Node* p = list.first; p; p = p->next) {
        writeRecord(out, p->record);
        if (p->next) out << '\n';
    }
}

bool readCatalog(istream& in, List& loaded, const string& currentDate, int& overdue) {
    string line;
    // отметка о пустом каталоге исключает записи, но допускает пустые строки
    bool markedEmpty = false;
    int number = 0;
    overdue = 0;
    while (getline(in, line)) {
        ++number;
        if (number == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        line = trim(line);
        if (line.empty()) continue;
        if (line == emptyCatalog && !loaded.first && !markedEmpty) {
            markedEmpty = true;
            continue;
        }
        Record r;
        if (markedEmpty || !readRecord(in, line, r, currentDate) || loaded.find(r.id)) {
            cout << "Ошибка в записи, начинающейся со строки " << number
                 << ". Проверьте кодировку UTF-8, поля и уникальность ID. Каталог не изменён.\n";
            return false;
        }
        number += FileFieldCount - 1;
        if (overduePlan(r, r.status, currentDate)) ++overdue;
        loaded.append(r);
    }
    if (!in.eof() || in.bad()) { cout << "Ошибка чтения. Каталог не изменён.\n"; return false; }
    if (!loaded.first && !markedEmpty) {
        cout << "Файл пуст. Каталог не изменён.\n";
        return false;
    }
    return true;
}

namespace fs = filesystem;

namespace {

bool validFileName(const string& name) {
    if (name.empty() || name.back() == '.' || name.back() == ' '
        || !validText(name) || name.find_first_of("<>:\"/\\|?*\t") != string::npos) return false;
    // windows считает служебным и имя с расширением, например con.txt
    const string stem = lower(trim(name.substr(0, name.find('.'))));
    if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul") return false;
    const string prefix = stem.substr(0, 3);
    if (prefix != "com" && prefix != "lpt") return true;
    const string number = stem.substr(3);
    return !(number == "¹" || number == "²" || number == "³"
             || (number.size() == 1 && number[0] >= '1' && number[0] <= '9'));
}

bool checkFile(const fs::path& path, bool saving, bool& exists) {
    error_code error;
    const fs::file_status info = fs::symlink_status(path, error);
    if (info.type() == fs::file_type::not_found) {
        exists = false;
        if (saving) {
            const fs::path folder = path.has_parent_path() ? path.parent_path() : fs::path(".");
            if (fs::is_directory(folder, error) && !error) return true;
            cout << "Папка для сохранения не найдена или недоступна.\n";
        } else cout << "Файл не найден.\n";
        return false;
    }
    exists = true;
    if (!error && fs::is_regular_file(info)) return true;
    cout << "Нужен доступный обычный файл. Папки и символические ссылки не подходят.\n";
    return false;
}

fs::path chooseFile(bool saving, bool& exists) {
    const char* prompt = saving
        ? "Имя или путь для сохранения (.txt добавится автоматически, Enter — media_catalog.txt, 0 — отмена): "
        : "Имя или путь для загрузки (.txt добавится автоматически, Enter — media_catalog.txt, 0 — отмена): ";
    fs::path path;
    bool ready;
    do {
        const string name = ask(prompt, false, false);
        if (name == "0") return {};
        bool valid;
        try {
            path = fs::u8path(name.empty() ? "media_catalog.txt" : name);
            const string filename = path.filename().u8string();
            valid = validFileName(filename);
            if (valid && (filename.size() < 4 || lower(filename.substr(filename.size() - 4)) != ".txt"))
                path += ".txt";
        } catch (const fs::filesystem_error&) {
            valid = false;
        }
        if (!valid) cout << "Недопустимое имя файла. Укажите обычное имя, например catalog.txt.\n";
        ready = valid && checkFile(path, saving, exists);
    } while (!ready);
    return path;
}

fs::path createStagingDirectory(const fs::path& target) {
    const string targetName = lower(target.filename().u8string());
    for (int i = 0; i < 100; ++i) {
        string name = ".media_catalog_saving";
        if (i > 0) name += "_" + to_string(i);
        if (name == targetName) continue;
        const fs::path candidate = target.parent_path() / name;
        error_code error;
        if (fs::create_directory(candidate, error)) return candidate;
        if (error && error != errc::file_exists) break;
    }
    return {};
}

bool saveFile(const List& list, const fs::path& path, bool exists) {
    // временный файл рядом с целевым, чтобы итоговое переименование не шло между дисками
    const fs::path staging = createStagingDirectory(path);
    if (staging.empty()) {
        cout << "Не удалось создать временную папку рядом с файлом.\n";
        return false;
    }
    error_code error;
    const fs::path temp = staging / "catalog.tmp";
    ofstream out(temp);
    writeCatalog(out, list);
    out.close();
    // если после выбора пути появился новый файл, разрешение на перезапись не получено
    bool nowExists;
    bool saved = out && checkFile(path, true, nowExists) && (exists || !nowExists);
    if (saved) {
        fs::rename(temp, path, error);
        saved = !error;
    }
    fs::remove(temp, error);
    fs::remove(staging, error);
    if (saved) cout << "Каталог сохранён.\nФайл: " << path.u8string() << '\n';
    else cout << "Ошибка записи. Укажите путь ещё раз или выберите другой файл.\n";
    return saved;
}

bool loadFile(List& list, const fs::path& path, const string& currentDate) {
    // В текстовом режиме Windows может принять байт 0x1A за конец файла.
    ifstream in(path, ios::binary);
    if (!in) { cout << "Не удалось открыть файл.\n"; return false; }

    // при ошибке временный список освободит прочитанные узлы, текущий каталог останется прежним
    List loaded;
    int overdue;
    if (!readCatalog(in, loaded, currentDate, overdue)) return false;
    list.swapWith(loaded);  // теперь деструктор временного списка освободит бывшие записи
    cout << "Каталог загружен.\n";
    if (overdue) cout << "Записей с просроченной плановой датой: " << overdue << ". " << reviewMessage;
    return true;
}

}  // namespace

bool save(const List& list) {
    const string currentDate = today();
    if (currentDate.empty()) {
        cout << "Не удалось определить текущую дату. Каталог не сохранён.\n";
        return false;
    }
    for (const Node* node = list.first; node; node = node->next) {
        if (!allowsStatus(node->record, node->record.status, currentDate)) {
            cout << "Каталог не сохранён. Проверьте дату, статус и оценку записи с ID "
                 << node->record.id << ".\n";
            return false;
        }
    }
    bool exists;
    fs::path path;
    do {
        path = chooseFile(true, exists);
        if (path.empty()) return false;
        if (exists) {
            cout << "Файл: " << path.u8string() << '\n';
            if (readInt("Файл уже существует (1 — перезаписать, 0 — отмена): ", 0, 1) == 0) return false;
        }
    } while (!saveFile(list, path, exists));
    return true;
}

bool load(List& list, const string& currentDate) {
    bool exists;
    fs::path path;
    do {
        path = chooseFile(false, exists);
        if (path.empty()) return false;
    } while (!loadFile(list, path, currentDate));
    return true;
}
