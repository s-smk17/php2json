#pragma once
// Синтаксический анализатор PHP (рекурсивный спуск) с синтаксически управляемой
// трансляцией: каждое правило грамматики сразу строит соответствующий JSON-узел.
// Попутно ведётся таблица символов и выводятся типы (PHP типизирован динамически).

#include <map>     // хранение пар ключ-значение
#include <string>
#include <vector>

#include "json.hpp"
#include "lexer.hpp"

// настройки парсера
struct Options {
    bool shortTypes = false;  // печатать типы строками "integer" вместо {"type":"builtin-type",...}
};

class Parser {
public:
    // конструктор, принимающий токены и настройки
    Parser(std::vector<Token> tokens, Options options);

    // основной метод разбора всей программы
    Json parseProgram();

private:
    // Результат разбора выражения: JSON-узел и выведенный статический тип.
    struct Expr {
        Json node;
        std::string type;
    };

    // Сведения о переменной в области видимости.
    struct VarInfo {
        std::string type;      // тип в текущей точке программы ("" — неизвестен)
        std::string declType;  // тип для декларации: объединение всех присвоенных типов
        bool explicitDecl = false;  // параметр / global / static — объявлен явно, не попадает в неявные
    };

    // Область видимости = одна подпрограмма (в PHP у блоков нет своей области).
    struct Scope {
        std::string name;    // имя подпрограммы
        bool isMain = false; // является ли основной областью

        // таблица переменных: имя -> информация о переменной
        std::map<std::string, VarInfo> vars;
        std::vector<std::string> order;  // порядок первого появления переменных

        // массивы для хранения частей JSON
        Json constants = Json::array();
        Json types = Json::array();
        Json explicitVars = Json::array();
        Json subroutines = Json::array();

        // типы возвращаемых значений функции
        std::vector<std::string> returnTypes;
        std::string declaredReturn;  // объявленный тип результата ("" — не указан)

        std::map<std::string, int> labels;                  // метка -> строка объявления
        std::vector<std::pair<std::string, Token>> gotos;   // переходы для проверки в конце подпрограммы
    };

    // информация о классе PHP
    struct ClassInfo {
        std::string parent; // родительский класс

        // имена и типы полей, методов и констант
        std::map<std::string, std::string> props, methods, consts;
    };

    // временные данные при разборе класса
    struct ClassCtx {
        std::string name;
        Json fields = Json::array();
        Json methods = Json::array();
    };

    std::vector<Token> toks_;   // все токены
    std::size_t pos_ = 0;      // позиция текущего токена
    Options opt_;             // настройки парсера
    std::vector<Scope> scopes_; // стек областей видимости

    std::map<std::string, std::string> funcTypes_;   // имя функции (нижний регистр) -> тип результата
    std::map<std::string, std::string> constTypes_;  // имя константы -> тип
    std::map<std::string, ClassInfo> classes_;       // имя класса (нижний регистр) -> сведения

    std::string currentClass_; // класс, который сейчас разбираем

    // Ограничение глубины рекурсии: защита от переполнения стека на патологическом входе.
    // constexpr — значение известно на этапе компиляции
    static constexpr int kMaxDepth = 500;

    int depth_ = 0;
    int loopDepth_ = 0;          // вложенность циклов и switch — для проверки break N / continue N
    bool writeContext_ = false;  // разбирается операнд ++/-- или =& — там допустимо $a[]

    // Временная установка значения переменной на время разбора (восстанавливается в деструкторе).
    // шаблон позволяет работать с разными типами
    template <class T>
    struct ScopedSet {
        T& ref;   // ссылка на исходную переменную
        T saved;  // сохраненное старое значение

        // запоминаем старое значение и устанавливаем новое
        ScopedSet(T& r, T v) : ref(r), saved(r) { ref = v; }

        // при уничтожении объекта возвращаем старое значение
        ~ScopedSet() { ref = saved; }

        // запрещаем копирование и присваивание
        ScopedSet(const ScopedSet&) = delete;
        ScopedSet& operator=(const ScopedSet&) = delete;
    };

    // проверяем, является ли выражение допустимым константным выражением
    void requireConstExpr(const Expr& e, const Token& at, bool allowNew) const;

    // объект для контроля глубины рекурсии
    struct DepthGuard {
        Parser& p; // ссылка на парсер

        // при создании увеличиваем глубину
        explicit DepthGuard(Parser& parser) : p(parser) {
            if (p.depth_ >= kMaxDepth) p.error("nesting is too deep");
            ++p.depth_;
        }

        // при уничтожении уменьшаем глубину
        ~DepthGuard() { --p.depth_; }

        // запрещаем копирование и присваивание
        DepthGuard(const DepthGuard&) = delete;
        DepthGuard& operator=(const DepthGuard&) = delete;
    };

    // --- работа с лексемами ---

    // возвращаем текущий токен по константной ссылке
    const Token& cur() const { return toks_[pos_]; }

    // смотрим токен на k позиций вперед
    const Token& peekTok(std::size_t k) const;

    // переход к следующему токену
    void advance();

    // проверяем, является ли токен оператором
    bool isOp(const char* op, std::size_t k = 0) const;

    // проверяем, является ли токен ключевым словом
    bool isKw(const char* kw, std::size_t k = 0) const;

    // проверяем оператор и переходим дальше, если он совпал
    bool acceptOp(const char* op);

    // то же самое для ключевого слова
    bool acceptKw(const char* kw);

    // ожидаем конкретный оператор, иначе ошибка
    void expectOp(const char* op);

    // ожидаем конкретное ключевое слово, иначе ошибка
    void expectKw(const char* kw);

    // проверяем конец инструкции
    void endStatement();

    // выбрасываем исключение
    [[noreturn]] void error(const std::string& msg) const;

    // --- типы и таблица символов ---

    // создает JSON-описание типа
    Json typeNode(const std::string& t) const;

    // разбирает объявленный тип PHP
    std::string parseTypeHint();

    // определяет имя класса
    std::string resolveClass(const std::string& name) const;

    // ищет тип члена класса, в том числе в родительских классах
    // which определяет, что ищем: поле, метод или константу
    std::string lookupMember(std::string cls, const std::string& name, int which) const;

    // определяет тип результата функции
    std::string functionType(const std::string& lname) const;

    // возвращает ссылку на текущую область видимости
    Scope& scope() { return scopes_.back(); }

    // создаем узлы обращения к переменной и константе
    Expr varRef(const std::string& name);
    Expr constRef(const std::string& name);

    // записываем тип переменной в таблицу символов
    void setVarType(const std::string& name, const std::string& t);

    // отмечаем выражение как объект, которому присваивается значение
    void markLvalue(Json& n);

    // обновляем тип после присваивания
    void updateTargetType(Json& n, const std::string& t);

    // предварительно проходим по токенам и собираем типы функций
    void prescan();

    // --- построители узлов ---

    // создает JSON-узел объявления переменной
    Json declarator(const std::string& name, const std::string& type, Json init, bool ref = false) const;

    // создает узел литерала, например числа или строки
    Json literal(const char* ctype, Json value) const;

    // создает узел вызова функции
    Expr callNode(const std::string& name, const std::vector<Expr>& args, const std::string& type) const;

    // собирает итоговое описание подпрограммы
    Json finishSubroutine(const std::string& name, const std::string& rtype, Json args, Json body);

    // --- выражения (от низшего приоритета к высшему) ---

    // выражения разбираются с учетом приоритета операций

    Expr parseExpr();             // or
    Expr parseKeywordXor();       // xor
    Expr parseKeywordAnd();       // and
    Expr parseTernary();          // ?:
    Expr parseBinary(int minPrec);  // ?? || && | ^ & == < . << + * instanceof

    // создает узел бинарной операции из двух операндов
    Expr makeBinary(const std::string& op, const Expr& l, const Expr& r);

    // разбирает ссылку на класс
    Json parseClassRef();

    Expr parseUnary();            // ! ~ - + ++ -- (cast) @
    Expr parsePow();              // **
    Expr parsePostfix(bool allowAssign = true);  // [] -> :: () ++ --  и присваивание

    // разбирает базовые части выражения
    Expr parsePrimary();

    // разбирает присваивание
    Expr parseAssignment(Expr target);

    // разбирает массив
    Expr parseArrayLiteral(const char* close);

    // разбирает создание объекта через new
    Expr parseNew();

    // разбирает обращение через ::
    Expr parseStaticAccess(const std::string& cls, const Json* classExpr = nullptr);

    // разбирает вызов функции
    Expr makeCall(const std::string& name);

    // разбирает аргументы функции
    std::vector<Expr> parseArgs();

    // разбирает строку с подстановками переменных
    Expr parseTemplate(const std::string& raw);

    // разбирает выражение внутри строки
    Expr parseSubExpression(const std::string& src, bool variableOnly);

    // разбирает список выражений через запятую
    Json parseExprList(const char* closer);

    // --- операторы ---

    // разбирает одну инструкцию
    Json parseStatement();

    // разбирает блок инструкций
    Json parseBlock();

    // разбирает инструкции до указанного ключевого слова
    Json parseStatementsUntil(std::initializer_list<const char*> stops);

    // отдельные функции для разных конструкций PHP
    Json parseIf();               // условие if
    Json parseWhile();            // цикл while
    Json parseDoWhile();          // цикл do while
    Json parseFor();              // цикл for
    Json parseForeach();          // цикл foreach
    Json parseSwitch();           // switch
    Json parseBreakContinue();    // break и continue
    Json parseReturn();           // return
    Json parseEcho();             // вывод текста

    Json parseGlobalDecl();       // глобальные переменные
    Json parseStaticDecl();       // статические переменные
    Json parseConstDecl();        // объявление константы
    Json parseDefine();           // define()
    Json parseGoto();             // переход к метке
    Json parseLabel();            // объявление метки

    Json parseFunctionDecl(ClassCtx* cls); // объявление функции или метода
    Json parseClassDecl();                // объявление класса
    Json parseEnumDecl();                 // объявление перечисления
};
