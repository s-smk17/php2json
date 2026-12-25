#pragma once  // чтобы заголовочный файл подключался только один раз

// Лексический анализатор PHP: превращает исходный текст в последовательность лексем.

#include <string>
#include <vector>

// перечисление всех возможных видов токенов
// enum class — перечисление с собственной областью видимости
enum class TokKind {
    End,         // конец входа
    InlineHtml,  // текст вне <?php ... ?>
    Variable,    // $name (text = name без $)
    Ident,       // идентификатор или ключевое слово
    Int,         // целое число (значение в ival)
    Real,        // вещественное число (значение в rval)
    String,      // строка без подстановок: '...' или nowdoc (text = готовое значение)
    Template,    // строка с подстановками: "..." или heredoc (text = сырой текст)
    Op           // оператор или знак пунктуации
};

// структура для хранения одного токена
struct Token {
    TokKind kind = TokKind::End; // тип токена
    std::string text;            // текст токена
    long long ival = 0;          // целочисленное значение
    double rval = 0.0;           // вещественное значение
    int line = 1;                // номер строки
    int col = 1;                 // номер столбца
};

// проверяет, может ли символ начинать идентификатор
bool isIdentStart(char c);

// проверяет, может ли символ входить в идентификатор
bool isIdentChar(char c);

// класс лексического анализатора
class Lexer {
public:
    // startInPhp = true — разбирать текст сразу как PHP-код (без <?php),
    // используется для подстановок вида "{$expr}" внутри строк.

    // конструктор, принимающий исходный код
    // explicit запрещает неявное преобразование в объект Lexer
    explicit Lexer(std::string source, bool startInPhp = false);

    // разбивает исходный код на токены и возвращает их вектор
    std::vector<Token> tokenize();

private:
    // внутренние данные анализатора
    std::string s_;       // исходный PHP-код
    std::size_t i_ = 0;   // текущая позиция в строке
    int line_ = 1;        // текущая строка
    int col_ = 1;         // текущий столбец
    bool php_;           // находимся ли внутри PHP-кода

    // возвращает символ на расстоянии k от текущей позиции
    // если вышли за пределы строки, возвращает '\0'
    // const означает, что метод не изменяет объект
    char peek(std::size_t k = 0) const { return i_ + k < s_.size() ? s_[i_ + k] : '\0'; }

    // перемещает текущую позицию на n символов
    void advance(std::size_t n = 1);

    // проверяет, начинается ли текст с указанной строки
    bool startsWith(const char* p) const;

    // то же самое, но без учета регистра
    bool startsWithCI(const char* p) const;

    // проверяет наличие открывающего PHP-тега
    bool isOpenTag() const;

    // выбрасывает исключение с описанием ошибки
    // noreturn означает, что функция не возвращает управление обычным способом
    [[noreturn]] void error(const std::string& msg) const;

    // пропускает пробелы и комментарии
    void skipSpaceAndComments();

    // считывает идентификатор
    std::string readIdent();

    // разбирает число
    Token lexNumber();

    // разбирает строку в одинарных кавычках
    Token lexSingleQuoted();

    // разбирает строку в двойных кавычках
    Token lexDoubleQuoted();

    // разбирает многострочную строку heredoc или nowdoc
    Token lexHeredoc();

    // разбирает оператор
    Token lexOperator();

    // пропускает содержимое фигурных скобок с учетом вложенности
    void skipBraced();

    // пропускает строку в кавычках
    void skipQuoted(char q);
};
