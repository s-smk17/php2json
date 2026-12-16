# php2json - транслятор PHP → JSON

Принимает программу на PHP и выдаёт её описание в JSON. (константы, операции, типы, переменные, подпрограммы, операторы).


## Доступные команды:
```bash
./build/php2json tests/03_functions.php          # JSON в stdout
./build/php2json prog.php -o prog.json           # JSON в файл
./build/php2json --short-types prog.php          # типы строками: "integer" вместо {"type":"builtin-type",...}
cat prog.php | ./build/php2json                  # чтение из stdin
./run_tests.sh                                   # проверить схему и типы
```
При ошибке программа печатает `файл: line N:M: сообщение` и завершается с кодом 1.


## Пример

ввели:
```php
<?php
$a = 2;
echo $a + 1;
```
получили:
```jsonc
{ "type": "subroutine-declaration", "subroutine-name": "main", "result-type": "void",
  "variables-section": [ { "type": "variables-declaration", "global": true, ...,
      "declarators": [ { "type": "declarator", "variable-type": "integer", "variable-name": "$a", ... } ] } ],
  "subroutine-body": { "type": "compound-statement", "statements": [
      { "type": "expression-statement", "expression": { "type": "assignment", "assignment-type": "integer",
          "variable": { "type": "variable-reference", "variable-name": "$a", "variable-usage": "lvalue", ... },
          "expression": { "type": "literal-constant", "constant-type": "integer", "constant-value": 2 } } },
      { "type": "expression-statement", "expression": { "type": "function-call", "function-name": "echo",
          "arguments": [ { "type": "sum", "result-type": "integer", "left": ..., "right": ... } ] } } ] } }
```


## Поддерживаются:
Литералы всех видов, переменные, константы (`const`, `define`), все арифметические, логические, побитовые операции, сравнения, присваивания и совмещённые присваивания, `++/--`, `?:`, `??`, приведения типов, строки с подстановками (`"$a"`, `"{$a['k']}"`, `"${a}"`), heredoc/nowdoc, массивы, индексация, `if/elseif/else`, `while`, `do-while`, `for`, `foreach`, `switch`, `break N`, `continue N`, `goto`/метки, альтернативный синтаксис (`if: … endif;`), HTML вне тегов, функции (типы параметров, значения по умолчанию, `&`-параметры, `...$rest`, `static`, `global`), классы и интерфейсы (наследование, свойства, константы, методы, `static`, `self/parent`, продвижение свойств в конструкторе), `new`, `->`, `?->`, `::`, `instanceof`, `enum`.

## Не поддерживаются: 
анонимные функции и `fn`, `match`, `try/catch/throw`, трейты, `list()`/деструктуризация, `yield`.
