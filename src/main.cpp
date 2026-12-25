// php2json — транслятор программ на PHP в JSON-описание по схеме из задания.
//   php2json [--short-types] [-o out.json] [input.php]

#include <fstream>   // работа с файлами
#include <iostream>  // ввод и вывод
#include <sstream>   // работа со строковыми потоками
#include <string>    // работа со строками

#include "lexer.hpp"   // лексический анализатор
#include "parser.hpp"  // синтаксический анализатор

// вывод справки о том, как пользоваться программой
// static — функция доступна только в этом файле
// void — функция ничего не возвращает
static void usage() {
    std::cerr << "Usage: php2json [options] [input.php]\n"
                 "  -o FILE         write JSON to FILE (default: standard output)\n"
                 "  --short-types   print types as plain strings (\"integer\") instead of type nodes\n"
                 "  -h, --help      show this help\n"
                 "Reads standard input if no input file is given.\n";
}

// argc — количество аргументов командной строки
// argv — массив строк с этими аргументами
int main(int argc, char** argv) {

    // пути к входному и выходному файлам
    std::string inPath, outPath;

    // настройки парсера
    Options opt;

    // начинаем с 1, так как argv[0] содержит имя программы
    for (int k = 1; k < argc; ++k) {
        std::string a = argv[k];

        // если пользователь запросил справку
        if (a == "-h" || a == "--help") {
            usage();
            return 0;

        // если указано, куда записать результат
        } else if (a == "-o") {

            // проверяем, есть ли следующий аргумент
            if (++k >= argc) {
                usage();
                return 2;
            }

            outPath = argv[k];

        // упрощенное представление типов в JSON
        } else if (a == "--short-types") {
            opt.shortTypes = true;

        // проверка на неизвестную опцию
        } else if (a.size() > 1 && a[0] == '-') {
            std::cerr << "php2json: unknown option " << a << "\n";
            usage();
            return 2;

        } else {
            // остальные аргументы считаем путем к входному файлу
            inPath = a;
        }
    }

    // здесь будет храниться исходный PHP-код
    std::string src;

    {
        // поток, в который записываем весь текст
        std::ostringstream ss;

        // если файл не указан, читаем из стандартного ввода
        if (inPath.empty() || inPath == "-") {
            ss << std::cin.rdbuf();
        } else {

            // открываем файл для чтения
            std::ifstream f(inPath, std::ios::binary);

            // проверяем, удалось ли открыть файл
            if (!f) {
                std::cerr << "php2json: cannot open " << inPath << "\n";
                return 1;
            }

            // читаем всё содержимое файла
            ss << f.rdbuf();
        }

        // получаем обычную строку из потока
        src = ss.str();
    }
    // потоки автоматически уничтожаются при выходе из блока

    // удаляем первые три байта, если это UTF-8 BOM
    // static_cast нужен для корректного сравнения байтов
    if (src.size() >= 3 && static_cast<unsigned char>(src[0]) == 0xEF && static_cast<unsigned char>(src[1]) == 0xBB &&
        static_cast<unsigned char>(src[2]) == 0xBF)
        src.erase(0, 3);  // UTF-8 BOM

    // обработка исключений
    try {

        // создаем лексический анализатор
        Lexer lexer(src);

        // разбиваем PHP-код на токены и передаем их парсеру
        Parser parser(lexer.tokenize(), opt);

        // разбираем программу и преобразуем результат в JSON
        // 2 — размер отступа при выводе
        std::string json = parser.parseProgram().dump(2);

        // если выходной файл не задан, выводим в консоль
        if (outPath.empty()) {
            std::cout << json;
        } else {

            // открываем файл для записи результата
            std::ofstream o(outPath, std::ios::binary);

            if (!o) {
                std::cerr << "php2json: cannot write " << outPath << "\n";
                return 1;
            }

            o << json;
        }

    // ловим стандартные исключения по константной ссылке
    // чтобы не копировать объект исключения
    } catch (const std::exception& e) {

        // e.what() возвращает описание ошибки
        std::cerr << "php2json: " << (inPath.empty() ? "<stdin>" : inPath) << ": " << e.what() << "\n";
        return 1;
    }

    // программа завершилась успешно
    return 0;
}
