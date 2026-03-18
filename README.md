# syn

`syn` e uma linguagem interpretada experimental com foco em integracao com IA e agentes.

O projeto implementa um pipeline classico:

```text
source file
  -> lexer
  -> parser
  -> AST
  -> interpreter
  -> output
```

Hoje o runtime ja executa scripts `.syn`, suporta fluxo basico de linguagem e integra com Ollama local para chamadas de IA e agentes com memoria.

---

# Estado atual

Comandos disponiveis:

```text
syn run <file.syn>
syn repl
syn version
```

Recursos ja implementados:

1. `print`
2. variaveis
3. funcoes
4. `if`
5. `loop`
6. `import ai`
7. `ai "prompt"`
8. `agent ... { role: "...", memory true }`
9. `agente.ask("...")`

Exemplos de sintaxe:

```syn
print "Ola mundo"
```

```syn
name = "Gadiegon"
print name
```

```syn
fn greet(nome) {
  print "Ola " + nome
}

greet("Dev")
```

```syn
loop 3 {
  print "oi"
}
```

```syn
import ai
print ai "Explique fusao nuclear em termos simples"
```

```syn
import ai

agent pesquisador {
  role: "cientista"
  memory true
}

print pesquisador.ask("Explique entropia em uma frase")
```

---

# Estrutura

```text
syn/
|-- src/
|-- includes/
|-- examples/
|-- CMakeLists.txt
`-- README.md
```

- `src/`: implementacao da CLI, lexer, parser e interpretador
- `includes/`: headers da linguagem
- `examples/`: scripts `.syn` de teste

---

# Compilacao

Gerar os arquivos de build:

```powershell
cmake -S . -B build
```

Compilar:

```powershell
cmake --build build
```

Executavel gerado:

```text
build/Debug/syn.exe
```

---

# Testar Do Zero

Se voce perdeu a sessao e quer voltar a testar no `cmd`, use:

```cmd
D:
cd \www2\lp\syn
chcp 65001
set SYN_OLLAMA_MODEL=llama3.2:1b
.\build\Debug\syn.exe run examples\teste4.syn
```

Para abrir o REPL:

```cmd
D:
cd \www2\lp\syn
chcp 65001
set SYN_OLLAMA_MODEL=llama3.2:1b
.\build\Debug\syn.exe repl
```

Para ver a versao:

```cmd
.\build\Debug\syn.exe version
```

---

# Exemplos

Arquivos disponiveis em `examples/`:

- `hello.syn`: print simples
- `teste2.syn`: variaveis
- `teste3.syn`: funcoes
- `teste4.syn`: chamada direta de IA
- `teste5.syn`: agente com role
- `teste6.syn`: agente com memoria

Rodando um exemplo:

```cmd
.\build\Debug\syn.exe run examples\teste6.syn
```

---

# Ollama

Para `ai "prompt"` e `agent.ask(...)` funcionarem, o Ollama precisa estar instalado e o modelo precisa existir localmente.

Exemplo de uso com o modelo atual:

```cmd
set SYN_OLLAMA_MODEL=llama3.2:1b
```

Se o terminal mostrar caracteres quebrados, rode:

```cmd
chcp 65001
```

---

# Proximos Passos

O roteiro inicial ja foi concluido em versao funcional. Os proximos avancos naturais agora sao:

1. operadores e expressoes mais completos
2. `else` e comparacoes
3. `return` em funcoes
4. modulos reais entre arquivos `.syn`
5. configuracao mais rica para agentes
6. memoria nomeada e persistente

