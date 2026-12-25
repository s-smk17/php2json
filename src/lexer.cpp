#include "lexer.hpp"

#include <cctype>     // проверка и преобразование символов
#include <climits>    // предельные значения целочисленных типов
#include <cstdlib>    // преобразование строк в числа
#include <cstring>    // работа с C-строками
#include <stdexcept> // стандартные исключения

// проверяем, может ли символ быть началом имени
bool isIdentStart(char c) {
    unsigned char u = static_cast<unsigned char>(c);
    return std::isalpha(u) || c == '_' || u >= 0x80;  // PHP допускает байты >= 0x80 (UTF-8) в именах
}

// в отличие от начала имени, дальше могут идти и цифры
bool isIdentChar(char c) {
    return isIdentStart(c) || std::isdigit(static_cast<unsigned char>(c));
}

// проверка, является ли символ цифрой
static bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

// конструктор лексера
// после двоеточия идет список инициализации полей
// std::move позволяет переместить строку вместо ее копирования
Lexer::Lexer(std::string source, bool startInPhp) : s_(std::move(source)), php_(startInPhp) {}

// перемещаемся по исходному тексту на n символов
void Lexer::advance(std::size_t n) {
    while (n-- > 0 && i_ < s_.size()) {

        // при переходе на новую строку сбрасываем номер столбца
        if (s_[i_] == '\n') { ++line_; col_ = 1; }
        else ++col_;

        ++i_;
    }
}

// проверяем совпадение строки p с текстом на текущей позиции
// compare возвращает 0, если строки совпадают
bool Lexer::startsWith(const char* p) const {
    return s_.compare(i_, std::strlen(p), p) == 0;
}

// "<?php" — открывающий тег, только если за ним пробельный символ или конец файла.
bool Lexer::isOpenTag() const {
    if (!startsWithCI("<?php")) return false;
    char c = peek(5);
    return c == '\0' || std::isspace(static_cast<unsigned char>(c));
}

// сравнение строк без учета регистра
bool Lexer::startsWithCI(const char* p) const {
    for (std::size_t k = 0; p[k]; ++k) {
        if (i_ + k >= s_.size()) return false;

        // tolower переводит символы в нижний регистр
        if (std::tolower(static_cast<unsigned char>(s_[i_ + k])) != std::tolower(static_cast<unsigned char>(p[k])))
            return false;
    }
    return true;
}

// формируем исключение с номером строки и столбца
void Lexer::error(const std::string& msg) const {
    throw std::runtime_error("line " + std::to_string(line_) + ":" + std::to_string(col_) + ": " + msg);
}

// основная функция лексера
// проходит по всему исходному тексту и формирует вектор токенов
std::vector<Token> Lexer::tokenize() {
    std::vector<Token> out;

    while (i_ < s_.size()) {

        // если сейчас находимся вне PHP-кода
        if (!php_) {
            // Режим HTML: всё до <?php или <?= выводится как есть (echo).
            Token html;
            html.kind = TokKind::InlineHtml;
            html.line = line_;
            html.col = col_;
            std::size_t start = i_;

            // ищем начало PHP-кода
            while (i_ < s_.size() && !isOpenTag() && !startsWith("<?=")) advance();

            if (i_ > start) {
                html.text = s_.substr(start, i_ - start);
                out.push_back(html); // добавляем токен в конец вектора
            }

            if (i_ >= s_.size()) break;

            if (startsWith("<?=")) {  // <?= expr ?>  ==  <?php echo expr; ?>
                Token e;
                e.kind = TokKind::Ident;
                e.text = "echo";
                e.line = line_;
                e.col = col_;
                advance(3);
                out.push_back(e);
            } else {
                advance(5);
            }

            // переходим в режим PHP
            php_ = true;
            continue;
        }

        // пробелы и комментарии не нужно превращать в токены
        skipSpaceAndComments();
        if (i_ >= s_.size()) break;

        if (startsWith("?>")) {  // закрывающий тег действует как ';'
            Token semi;
            semi.kind = TokKind::Op;
            semi.text = ";";
            semi.line = line_;
            semi.col = col_;
            out.push_back(semi);
            advance(2);

            // пропускаем перенос строки после закрывающего тега
            if (peek() == '\n') advance();
            else if (peek() == '\r' && peek(1) == '\n') advance(2);

            php_ = false;
            continue;
        }

        // запоминаем позицию начала токена
        int line = line_, col = col_;
        char c = peek();
        Token t;

        if ((c == 'b' || c == 'B') && (peek(1) == '\'' || peek(1) == '"' || (peek(1) == '<' && peek(2) == '<' && peek(3) == '<'))) {
            advance();  // b"..." — "бинарная" строка, в PHP то же самое, что обычная
            c = peek();
        }

        // определяем вид токена по текущему символу

        // переменная начинается с $
        if (c == '$' && isIdentStart(peek(1))) {
            advance();
            t.kind = TokKind::Variable;
            t.text = readIdent();

        } else if (isIdentStart(c) || (c == '\\' && isIdentStart(peek(1)))) {
            // Имя, возможно с пространством имён: \Foo\Bar -> Foo\Bar
            t.kind = TokKind::Ident;
            if (c == '\\') advance();
            t.text = readIdent();

            while (peek() == '\\' && isIdentStart(peek(1))) {
                advance();
                t.text += '\\';
                t.text += readIdent();
            }

        // число
        } else if (isDigit(c) || (c == '.' && isDigit(peek(1)))) {
            t = lexNumber();

        // строки разных видов
        } else if (c == '\'') {
            t = lexSingleQuoted();
        } else if (c == '"') {
            t = lexDoubleQuoted();
        } else if (startsWith("<<<")) {
            t = lexHeredoc();
        } else if (c == '`') {
            error("backtick (shell) operator is not supported");
        } else {
            t = lexOperator();
        }

        // записываем позицию токена и добавляем его в вектор
        t.line = line;
        t.col = col;
        out.push_back(t);
    }

    // добавляем специальный токен конца входного текста
    Token end;
    end.kind = TokKind::End;
    end.line = line_;
    end.col = col_;
    out.push_back(end);

    return out;
}

// пропускаем пробелы и комментарии PHP
void Lexer::skipSpaceAndComments() {
    while (i_ < s_.size()) {
        char c = peek();

        if (std::isspace(static_cast<unsigned char>(c))) {
            advance();

        // однострочные комментарии
        } else if (c == '#' || (c == '/' && peek(1) == '/')) {
            // Однострочный комментарий заканчивается на конце строки или перед ?>
            while (i_ < s_.size() && peek() != '\n' && !startsWith("?>")) advance();

        // многострочные комментарии
        } else if (c == '/' && peek(1) == '*') {
            advance(2);
            while (i_ < s_.size() && !startsWith("*/")) advance();
            if (i_ >= s_.size()) error("unterminated comment");
            advance(2);
        } else {
            break;
        }
    }
}

// считываем имя переменной, функции и т.д.
std::string Lexer::readIdent() {
    std::string r;

    // продолжаем, пока символы допустимы в идентификаторе
    while (i_ < s_.size() && isIdentChar(peek())) {
        r += peek();
        advance();
    }
    return r;
}

// разбор целых и вещественных чисел
Token Lexer::lexNumber() {
    Token t;
    std::string digits;
    int base = 10;       // основание системы счисления
    bool isReal = false; // вещественное ли число

    // определяем систему счисления по префиксу
    if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X')) { base = 16; advance(2); }
    else if (peek() == '0' && (peek(1) == 'b' || peek(1) == 'B')) { base = 2; advance(2); }
    else if (peek() == '0' && (peek(1) == 'o' || peek(1) == 'O')) { base = 8; advance(2); }

    if (base != 10) {

        // считываем цифры, пропуская разделители _
        while (std::isxdigit(static_cast<unsigned char>(peek())) || peek() == '_') {
            if (peek() != '_') digits += peek();
            advance();
        }

        if (digits.empty()) error("malformed number literal");

    } else {

        // лямбда-функция для считывания цифр
        // auto — компилятор сам определяет тип переменной
        // [&] — захват используемых внешних переменных по ссылке
        auto readDigits = [&] {
            while (isDigit(peek()) || (peek() == '_' && isDigit(peek(1)))) {
                if (peek() != '_') digits += peek();
                advance();
            }
        };

        readDigits();

        // проверяем наличие дробной части
        if (peek() == '.' && isDigit(peek(1))) {  // дробная часть
            isReal = true;
            digits += '.';
            advance();
            readDigits();

        } else if (peek() == '.' && !digits.empty()) {  // "3." — тоже вещественное, как в PHP
            isReal = true;
            digits += '.';
            advance();
        }

        // проверка числа в научной записи, например 2e5
        if ((peek() == 'e' || peek() == 'E') &&
            (isDigit(peek(1)) || ((peek(1) == '+' || peek(1) == '-') && isDigit(peek(2))))) {  // порядок
            isReal = true;
            digits += 'e';
            advance();

            if (peek() == '+' || peek() == '-') { digits += peek(); advance(); }
            readDigits();
        }

        if (!isReal && digits.size() > 1 && digits[0] == '0') {  // 0755 — восьмеричное
            base = 8;
            digits = digits.substr(1);
        }
    }

    // преобразуем строку в вещественное число
    if (isReal) {
        t.kind = TokKind::Real;

        // c_str возвращает C-строку
        // strtod преобразует ее в double
        t.rval = std::strtod(digits.c_str(), nullptr);
        t.text = digits;
        return t;
    }

    // Целое: накапливаем с контролем переполнения. При переполнении PHP превращает число в float.
    unsigned long long acc = 0;
    long double approx = 0;
    bool overflow = false;

    // преобразуем цифры в числовое значение
    for (char d : digits) {

        // тернарный оператор: условие ? значение1 : значение2
        int v = isDigit(d) ? d - '0' : std::tolower(static_cast<unsigned char>(d)) - 'a' + 10;

        // цифра должна быть меньше основания системы счисления
        if (v >= base) error("invalid digit in number literal");

        approx = approx * base + v;

        // проверяем переполнение до умножения
        if (!overflow) {
            if (acc > (static_cast<unsigned long long>(LLONG_MAX) - v) / base) overflow = true;
            else acc = acc * base + v;
        }
    }

    // при переполнении сохраняем число как вещественное
    if (overflow) {
        t.kind = TokKind::Real;
        t.rval = static_cast<double>(approx);
    } else {
        t.kind = TokKind::Int;
        t.ival = static_cast<long long>(acc);
    }

    t.text = digits;
    return t;
}

// разбор строки в одинарных кавычках
Token Lexer::lexSingleQuoted() {
    // В '...' экранируются только \' и \\ — остальное буквально.
    Token t;
    advance(); // пропускаем открывающую кавычку
    std::string v;

    while (true) {
        if (i_ >= s_.size()) error("unterminated string");
        char c = peek();

        // обработка экранированных символов
        if (c == '\\' && (peek(1) == '\\' || peek(1) == '\'')) {
            v += peek(1);
            advance(2);

        // закрывающая кавычка
        } else if (c == '\'') {
            advance();
            break;
        } else {
            v += c;
            advance();
        }
    }

    t.kind = TokKind::String;
    t.text = v;
    return t;
}

// разбор строки в двойных кавычках
Token Lexer::lexDoubleQuoted() {
    // Сохраняем сырой текст: escape-последовательности и подстановки $var / {$expr} разбирает парсер.
    Token t;
    advance();
    std::size_t start = i_;

    while (true) {
        if (i_ >= s_.size()) error("unterminated string");
        char c = peek();

        // пропускаем экранированный символ
        if (c == '\\') { advance(2); continue; }

        if (c == '"') break;

        // пропускаем выражения внутри строки
        if (c == '{' && peek(1) == '$') { skipBraced(); continue; }
        if (c == '$' && peek(1) == '{') { advance(); skipBraced(); continue; }  // "${name}"
        advance();
    }

    // выделяем содержимое строки между кавычками
    t.text = s_.substr(start, i_ - start);
    advance();
    t.kind = TokKind::Template;
    return t;
}

// пропускаем выражение в фигурных скобках
void Lexer::skipBraced() {
    // Пропуск {$ ... } с учётом вложенных скобок и строк внутри: "{$a["key"]}"
    int depth = 0; // глубина вложенности скобок

    do {
        if (i_ >= s_.size()) error("unterminated {$...} in string");
        char c = peek();

        // открывающая скобка увеличивает глубину,
        // закрывающая уменьшает
        if (c == '{') { ++depth; advance(); }
        else if (c == '}') { --depth; advance(); }
        else if (c == '\'' || c == '"') skipQuoted(c);
        else advance();

    } while (depth > 0);
}

// пропускаем строку до закрывающей кавычки
void Lexer::skipQuoted(char q) {
    advance();

    while (i_ < s_.size() && peek() != q) {
        if (peek() == '\\') advance();
        advance();
    }

    if (i_ >= s_.size()) error("unterminated string");
    advance();
}

// разбор многострочных строк PHP
Token Lexer::lexHeredoc() {
    // <<<ID ... ID  (heredoc, с подстановками)   <<<'ID' ... ID  (nowdoc, без подстановок)
    Token t;
    advance(3);

    // пропускаем пробелы после <<<
    while (peek() == ' ' || peek() == '\t') advance();
    char q = 0;

    // определяем вид кавычек, если они есть
    if (peek() == '\'' || peek() == '"') { q = peek(); advance(); }

    // считываем метку строки
    if (!isIdentStart(peek())) error("invalid heredoc label");
    std::string label = readIdent();

    if (q) {
        if (peek() != q) error("invalid heredoc label");
        advance();
    }

    // после метки должен быть перенос строки
    if (peek() == '\r') advance();
    if (peek() != '\n') error("newline expected after heredoc label");
    advance();

    // сохраняем все строки до закрывающей метки
    std::vector<std::string> lines;
    std::size_t indent = 0;

    while (true) {
        if (i_ >= s_.size()) error("unterminated heredoc");

        // ls — начало строки, le — конец строки
        std::size_t ls = i_;
        std::size_t le = s_.find('\n', i_);

        // npos означает, что символ не найден
        if (le == std::string::npos) le = s_.size();

        std::string ln = s_.substr(ls, le - ls);

        if (!ln.empty() && ln.back() == '\r') ln.pop_back();

        // определяем размер отступа
        std::size_t ws = 0;
        while (ws < ln.size() && (ln[ws] == ' ' || ln[ws] == '\t')) ++ws;

        // проверяем, является ли строка закрывающей меткой
        if (ln.compare(ws, label.size(), label) == 0 &&
            (ws + label.size() == ln.size() || !isIdentChar(ln[ws + label.size()]))) {
            indent = ws;  // отступ закрывающей метки снимается со всех строк (PHP 7.3+)
            advance(ws + label.size());
            break;
        }

        lines.push_back(ln);
        advance(le - ls + (le < s_.size() ? 1 : 0));
    }

    // собираем содержимое многострочной строки
    std::string body;
    int braceDepth = 0;  // строки, начинающиеся внутри {$ ... }, — часть выражения, отступ у них не снимается

    for (std::size_t k = 0; k < lines.size(); ++k) {

        // константная ссылка, чтобы не копировать строку
        const std::string& ln = lines[k];

        std::size_t cut = 0;

        // удаляем отступы вне вложенного выражения
        if (braceDepth == 0) {
            while (cut < indent && cut < ln.size() && (ln[cut] == ' ' || ln[cut] == '\t')) ++cut;
            if (cut < indent && cut < ln.size())  // непустая строка левее закрывающей метки — ошибка в PHP
                throw std::runtime_error("heredoc body line " + std::to_string(k + 1) +
                                         ": indentation is less than that of the closing marker");
        }

        if (k) body += '\n';
        body += ln.substr(cut);

        if (q == '\'') continue;  // в nowdoc подстановок нет

        // отслеживаем вложенность фигурных скобок
        for (std::size_t p = 0; p < ln.size(); ++p) {
            char ch = ln[p];

            if (braceDepth == 0) {
                if (ch == '\\') ++p;
                else if (ch == '{' && p + 1 < ln.size() && ln[p + 1] == '$') { braceDepth = 1; ++p; }
            } else if (ch == '{') ++braceDepth;
            else if (ch == '}') --braceDepth;
        }
    }

    // определяем тип строки в зависимости от кавычек
    t.kind = (q == '\'') ? TokKind::String : TokKind::Template;
    t.text = body;
    return t;
}

// распознавание операторов
Token Lexer::lexOperator() {
    // Принцип "самого длинного совпадения": сначала 3-символьные, потом 2- и 1-символьные.

    // static — массивы существуют на протяжении работы программы
    static const char* ops3[] = {"<<=", ">>=", "**=", "...", "<=>", "===", "!==", "?\?=", "?->"};
    static const char* ops2[] = {"++", "--", "->", "=>", "::", "==", "!=", "<>", "<=", ">=", "&&", "||", "??",
                                 "+=", "-=", "*=", "/=", ".=", "%=", "&=", "|=", "^=", "<<", ">>", "**"};

    Token t;
    t.kind = TokKind::Op;

    // range-based for — перебор элементов массива
    for (const char* op : ops3)
        if (startsWith(op)) { t.text = op; advance(3); return t; }

    for (const char* op : ops2)
        if (startsWith(op)) {
            t.text = op;
            if (t.text == "<>") t.text = "!=";  // <> — синоним !=
            advance(2);
            return t;
        }

    // проверяем одиночные операторы
    char c = peek();

    // strchr ищет символ в C-строке
    if (c != '\0' && std::strchr("+-*/%=<>!.,;()[]{}?:&|^~@$", c)) {
        t.text = std::string(1, c);
        advance();
        return t;
    }

    // если символ не распознан, сообщаем об ошибке
    error(std::string("unexpected character '") + c + "'");
}
