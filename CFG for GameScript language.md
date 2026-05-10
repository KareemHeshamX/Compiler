# CFG for GameScript language

1- High-Level Structure :


<program> ::= <import_stmt>* <function_list>

<import_stmt> ::= "#import" "engine"

<function_list> ::= <function> <function_list> | ε


2- Functions :


<function> ::= <type> <identifier> "(" <params> ")" <block>

<params> ::= <param_list> | ε

<param_list> ::= <param> ("," <param>)*

<param> ::= <type> <identifier>


3- Data Types :


<type> ::= "score" | "value" | "player" | "state"


4- Blocks & Statements :


<block> ::= "{" <statement_list> "}"


<statement_list> ::= <statement> <statement_list> | ε


5- Statements :


<statement> ::= <declaration>


| <assignment>


| <if_stmt>


| <while_stmt>


| <for_stmt>


| <return_stmt>


| <io_stmt>


| <function_call> ";"


6- Variable Declaration :


<declaration> ::= <type> <identifier> ";"


| <type> <identifier> "=" <expression> ";"


7- Assignment :


<assignment> ::= <identifier> "=" <expression> ";"


8- Input / Output :


<io_stmt> ::= "display" <expression> ";"


| "read" <identifier> ";"


9- If / Else (check / fallback) :


<if_stmt> ::= "check" "(" <expression> ")" <block> <else_part>

<else_part> ::= "fallback" <block> | ε


10- While Loop :


<while_stmt> ::= "loop" "(" <expression> ")" <block>


11- For Loop (iterate) :
<for_stmt> ::= "iterate" "(" <for_init> ";" <expression> ";"
<for_update> ")" <block>

<for_init> ::= <type> <identifier> "=" <expression>

<for_update> ::= <assignment_no_semicolon>
| <identifier> "++"
| <identifier> "--"

<assignment_no_semicolon> ::= <identifier> "=" <expression>

12- Return Statement


<return_stmt> ::= "end" <expression> ";"

13- Function Call :
<function_call> ::= <identifier> "(" <arguments> ")"

<arguments> ::= <arg_list> | ε

<arg_list> ::= <expression> ("," <expression>)*


14- Expressions :
<expression> ::= <term> (( "+" | "-" ) <term>)*

<term> ::= <factor> (( "*" | "/" ) <factor>)*

<factor> ::= <identifier>
| <number>
| <string>
| <boolean>
| "(" <expression> ")"
| <function_call>

15- Literals :
<number> ::= <integer> | <double>

<boolean> ::= "true" | "false"

<string> ::= '"' <char_sequence> '"'
16- Identifiers :


<identifier> ::= letter (letter | digit)*


