#include "catalog.h"

#include <exception>
#include <iostream>

using namespace std;

int main() {
    configureConsole();
    List list;
    bool dirty = false;  // изменения в каталоге ещё нужно сохранить
    try {
        cout << "Добро пожаловать в каталог кинопроизведений!\n\n"
             << "вам будет представлено меню, где:\n"
             << "1–5 — добавить, найти, изменить, удалить или показать записи\n"
             << "6 — сортировать каталог (нужно минимум две записи), 9 — фильтровать\n"
             << "7 — сохранить каталог в .txt, 8 — загрузить файл (например, example_catalog.txt)\n"
             << "0 — выход. После каждой команды и каждого поля нажимайте Enter.\n\n"
             << "Формат ввода и ограничения\n"
             << "ID — уникальное целое число от 1 до 2147483647. Название обязательно.\n"
             << "Тип — 1 для фильма, 2 для сериала, 3 для короткометражки.\n"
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
             << "При сохранении расширение .txt добавляется автоматически.\n";
        pauseMenu(true);

        bool finished = false;  // выход возможен после обработки несохранённых изменений
        do {
            const string currentDate = today();
            if (currentDate.empty()) { cerr << "Не удалось определить текущую дату.\n"; return 1; }
            const int count = list.count;
            const int command = readMenu(count);
            if (command < 0) {
                cout << "Введите целое число от 0 до 9.\n";
            } else if (command == 0) {
                finished = confirmReplace(list, dirty);
            } else if (count == 0 && ((command >= 2 && command <= 6) || command == 9)) {
                cout << "Каталог пуст. Сначала добавьте или загрузите записи.\n";
            } else if (command == 6 && count == 1) {
                cout << "Для сортировки нужно минимум две записи.\n";
            } else {
                switch (command) {
                case 1: add(list, currentDate); dirty = true; break;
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
