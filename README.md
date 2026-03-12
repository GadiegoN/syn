# syn

**syn** é uma linguagem de programação em desenvolvimento.
Este repositório contém a implementação inicial do runtime da linguagem e a infraestrutura base para execução de arquivos `.syn`.

O objetivo do projeto é construir uma linguagem interpretada com pipeline clássico de execução:

```
source file
   ↓
lexer
   ↓
parser
   ↓
AST
   ↓
interpreter
   ↓
output
```

No estágio atual (Mês 1 — Atualização 2), o projeto implementa a CLI da linguagem,
leitura de arquivos `.syn` e um **lexer inicial** responsável por transformar
o código fonte em tokens.

---

# Estado atual do projeto

A implementação atual fornece um executável chamado **syn** com suporte ao comando:

```
syn run <file.syn>
```

Nesta fase o executável:

1. recebe argumentos da linha de comando
2. abre o arquivo `.syn`
3. lê todo o conteúdo do arquivo
4. imprime o código fonte no terminal

A linguagem ainda **não interpreta o código**.
O objetivo desta etapa é estabelecer a infraestrutura necessária para as próximas fases do compilador.

---

# Estrutura do projeto

```
syn/
├─ src/
│  ├─ main.cpp
│  ├─ lexer.cpp
│  └─ token.cpp
│
├─ includes/
│  ├─ lexer.hpp
│  └─ token.hpp
│
├─ examples/
│  └─ hello.syn
│
├─ CMakeLists.txt
└─ README.md
```

**src/**
Contém o código fonte da linguagem.

**include/**
Reservado para headers e interfaces públicas do projeto.

**examples/**
Arquivos de exemplo escritos em `.syn`.

**CMakeLists.txt**
Configuração de build usando CMake.

---

# Objetivo da linguagem

syn é uma linguagem experimental voltada para integração nativa com IA e agentes inteligentes.
O objetivo do projeto é explorar novas formas de interação entre código e modelos de linguagem.

---

# Compilação

Este projeto utiliza **CMake** para gerar o sistema de build.

Gerar arquivos de build:

```
cmake -S . -B build
```

Compilar o projeto:

```
cmake --build build
```

Após a compilação o executável será gerado em:

```
build/Debug/syn.exe
```

---

# Executando um arquivo `.syn`

Execute o exemplo incluído no projeto:

```
build\Debug\syn.exe run examples\hello.syn
```

Saída esperada:

```
TOKEN PRINT
TOKEN STRING "Hello world"
TOKEN EOF
```

---

# Exemplo de código

`examples/hello.syn`

```
print "Hello world"
```

Neste estágio da implementação o código é processado pelo lexer, que converte o source em uma sequência de tokens.

---

# Roadmap imediato

Próximas etapas do desenvolvimento da linguagem:

1. ~~Lexer — tokenização do código fonte~~
2. Parser — construção da árvore de sintaxe (AST)
3. AST — representação estrutural do programa
4. Interpreter — execução da árvore de sintaxe

Ao final dessas etapas o seguinte código deverá funcionar:

```
print "Hello world"
```

com saída:

```
Hello world
```

---

# Licença

Este projeto está em desenvolvimento inicial.
