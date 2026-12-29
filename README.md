# AnonimizadorCrack

Auditoria diferencial de segurança e privacidade da biblioteca .NET **Anonimizador**, versão 0.1.0.

Este projeto investiga se os dados pessoais são efetivamente protegidos pela camada de pseudonimização e verifica propriedades da transformação de CPF em um ambiente controlado. O objetivo é detectar falhas de implementação e oferecer testes reproduzíveis, não recuperar dados pessoais de terceiros.

## Resumo da descoberta

Os testes confirmaram que determinadas colunas contendo dados pessoais podem ser liberadas sem transformação quando o nome da coluna se parece com o de uma chave interna do banco de dados. Isso ocorre inclusive com a política `UnclassifiedPolicy.Block`.

A falha está na **lógica de classificação das colunas**, e não em uma quebra demonstrada do AES-256 ou do FF1.

## Estrutura do repositório

```text
AnonimizadorCrack/
├── Anonimizador-main/                 # Código-fonte original
│   ├── src/                           # Biblioteca .NET
│   ├── tests/                         # Testes originais
│   ├── docs/                          # Documentação original
│   ├── LICENSE
│   └── NOTICE
└── anonimizador-differential-audit/
    ├── audit.cpp                     # Analisador C++23
    ├── Makefile                      # Compilação do auditor
    ├── README.md
    └── Probe/
        ├── Probe.csproj              # Referência à biblioteca original
        └── Program.cs                # Gerador de testes sintéticos
```

A biblioteca foi incluída para permitir a reprodução dos experimentos sobre a versão analisada. Ela foi mantida separada do auditor, sem incorporar mudanças ao código-fonte original.

## Como funciona a biblioteca analisada

O Anonimizador envolve um `DbDataReader` para transformar os valores retornados por uma consulta antes de entregá-los à aplicação consumidora. Identifica o tipo de dado principalmente pelos metadados das colunas e emprega transformações determinísticas, de forma que o mesmo CPF e a mesma chave geram o mesmo substituto.

| Tipo de dado | Técnica declarada pela biblioteca |
|---|---|
| CPF, CNPJ e telefone | FF1, criptografia com preservação de formato |
| Nome e e-mail | HMAC-SHA256 e dicionários |
| Chaves internas | Preservadas para manter os relacionamentos |

A pseudonimização é diferente da anonimização. A transformação reversível e o determinismo mantêm relações entre registros, mas não eliminam a possibilidade de reidentificação nem substituem as permissões e restrições de acesso ao banco.

## Metodologia

O experimento tem dois componentes:

1. **Probe (.NET):** instancia a biblioteca original com duas chaves públicas e fixas, destinadas exclusivamente a testes. Utiliza tabelas em memória, sem estabelecer conexão com um banco de dados real.
2. **Auditor (C++23):** recebe os resultados da Probe pela entrada padrão, valida a integridade do conjunto de testes e calcula as métricas.

O auditor avalia:

- Se colunas com valores sensíveis conhecidos são transformadas ou bloqueadas.
- Comportamento das políticas `Pass` e `Block`.
- Validade dos dígitos verificadores dos CPFs transformados.
- Colisões entre entradas sintéticas distintas.
- Determinismo em chamadas repetidas.
- Normalização de CPFs com e sem máscara.
- Pontos fixos observados e coincidências entre saídas de duas chaves de teste.
- Distribuição da distância de Hamming decimal entre saídas de 1.024 pares de entradas que diferem em um único dígito da base.

Os CPFs gerados são números de teste com dígitos verificadores matematicamente válidos; sua situação cadastral não é consultada. Não devem ser usados fora do ambiente de testes.

## Compilação e execução

### Requisitos

- Linux.
- Compilador C++23 (Clang++ recomendado, ou G++).
- GNU Make.
- SDK .NET 10, de acordo com o `global.json` da biblioteca original.
- Runtime .NET 8 ou um runtime superior, mediante configuração de compatibilidade.

No Ubuntu, quando o pacote estiver disponível:

```bash
sudo apt update
sudo apt install clang lld make dotnet-sdk-10.0
```

Verifique o SDK e os runtimes instalados:

```bash
dotnet --list-sdks
dotnet --list-runtimes
```

### Obter o repositório e compilar

```bash
git clone https://github.com/victormeloasm/AnonimizadorCrack.git
cd AnonimizadorCrack/anonimizador-differential-audit

make CXX=clang++ LDFLAGS=-fuse-ld=lld
dotnet build Probe/Probe.csproj -c Release
```

O caminho relativo para a biblioteca original já consta no projeto da Probe. Não é necessário alterar os arquivos da biblioteca.

Se preferir o G++:

```bash
make CXX=g++
```

### Executar a auditoria

Com o runtime .NET 8 instalado:

```bash
set -o pipefail
dotnet Probe/bin/Release/net8.0/Probe.dll | ./audit
```

Se houver somente runtime .NET de versão superior, é possível testar com a configuração de roll-forward:

```bash
set -o pipefail
DOTNET_ROLL_FORWARD=Major dotnet Probe/bin/Release/net8.0/Probe.dll | ./audit
```

A execução em outro runtime pode apresentar diferenças de comportamento em relação ao ambiente nativo .NET 8.

Não é necessário fornecer CPFs, uma chave de produção ou credenciais de banco de dados. Os insumos são gerados automaticamente pela Probe.

### Códigos de saída

| Código | Interpretação |
|---|---|
| 0 | Nenhuma violação encontrada nos testes executados |
| 1 | Uma ou mais violações de política ou invariantes detectadas |
| 2 | Entrada do auditor inválida ou incompleta |

## Resultados observados

A execução reportada no Linux, utilizando `DOTNET_ROLL_FORWARD=Major`, apresentou seis falhas de política.

### Classificação e proteção de colunas

| Coluna sintética | Política Pass | Política Block |
|---|---|---|
| `IdCliente` | Preservado (esperado) | Preservado (esperado) |
| `IdCpf` | **Inalterado — falha** | **Inalterado — falha** |
| `cpf` | Transformado (esperado) | Transformado (esperado) |
| `cpf_id` | **Inalterado — falha** | **Inalterado — falha** |
| `email` | Transformado (esperado) | Transformado (esperado) |
| `id_email` | **Inalterado — falha** | **Inalterado — falha** |
| `observacao` | Preservado (esperado neste controle) | Bloqueado (esperado) |

A coluna `IdCliente` é um controle contendo um identificador interno não sensível. A coluna `observacao` também é um controle sem dados pessoais.

As seis falhas correspondem a três nomenclaturas de colunas sensíveis, observadas sob duas políticas distintas. Não representam seis vulnerabilidades independentes.

### Propriedades da transformação de CPF

| Métrica | Resultado observado |
|---|---:|
| Pares de entradas | 1.024 |
| Entradas distintas na chave principal | 2.048 |
| Saídas com dígitos verificadores inválidos | 0 |
| Colisões | 0 |
| Inconsistências em chamadas repetidas | 0 |
| Inconsistências entre formatos | 0 |
| Pontos fixos observados | 0 |
| Saídas iguais sob as duas chaves de teste | 0 |

### Distribuição diferencial

A distância é calculada sobre os nove dígitos da base do CPF, excluindo os verificadores, que dependem da base.

| Dígitos alterados na saída | Quantidade de pares |
|---:|---:|
| 0 | 0 |
| 1 | 0 |
| 2 | 0 |
| 3 | 0 |
| 4 | 1 |
| 5 | 5 |
| 6 | 42 |
| 7 | 155 |
| 8 | 415 |
| 9 | 406 |

**Média observada:** 8,145 dos nove dígitos (90,50%).

**Referência heurística:** 8,1 dos nove dígitos (90%), considerando dígitos independentes e uniformemente distribuídos.

Essas medidas descrevem a amostra e são compatíveis com a difusão esperada nesse experimento. Não constituem prova de segurança criptográfica, nem uma demonstração de recuperação de chave ou texto original.

## Causa raiz e impacto

A prioridade das regras em [ColumnClassifier.cs](Anonimizador-main/src/Anonimizador/Classification/ColumnClassifier.cs) permite que a identificação de chaves internas preceda a heurística de classificação de dados pessoais. A decisão é influenciada por padrões de nome e tipo definidos em [InternalKeyGuard.cs](Anonimizador-main/src/Anonimizador/Classification/Rules/InternalKeyGuard.cs).

Metadados de uma coluna podem indicar que ela é uma chave interna, mas não garantem que seu conteúdo seja destituído de dados pessoais. Bancos legados podem, por exemplo, empregar documentos como chaves naturais.

Na presença desse tipo de classificação incorreta, o valor pode chegar integralmente à aplicação consumidora, inclusive quando o operador acredita estar utilizando a política de bloqueio.

O impacto em um ambiente real depende do esquema, provedor, regras explícitas, permissões e das consultas autorizadas. O experimento confirma o comportamento em uma tabela sintética com origem de coluna conhecida.

## Recomendações de segurança

- Não tratar nomes ou tipos de colunas como autorização automática para liberar dados.
- Priorizar regras explícitas de proteção e tratar classificações ambíguas de maneira conservadora.
- Configurar uma lista de colunas não sensíveis que podem ser expostas sem transformação.
- Testar chaves naturais e conflitos entre classificações antes da implantação.
- Restringir o acesso do agente de IA a uma camada de dados previamente sanitizados e consultas autorizadas.
- Manter segredos e dados reais fora dos testes; reexecutar a auditoria após alterações na política.

## Limitações

- Esta análise não demonstra uma quebra do FF1, do AES-256 ou do HKDF.
- Não foi efetuada recuperação de CPFs reais, associação de identidades ou busca de chaves secretas.
- A ausência de colisões, pontos fixos e inconsistências em uma amostra não estabelece a ausência global desses fenômenos.
- Não foram auditados exaustivamente todos os provedores SQL, formatos, tipos de dados ou combinações de regras.
- A avaliação estatística é descritiva e não constitui uma prova formal.

## Créditos e licença

A biblioteca original **Anonimizador** é de Eduardo Fritsch Silva e está disponível em [Grogww/Anonimizador](https://github.com/Grogww/Anonimizador), sob a Apache License 2.0. O código original incluído neste repositório corresponde ao snapshot `f26909570340695a3cf4fdf9f3346b3dfca9c438`. Os arquivos [LICENSE](Anonimizador-main/LICENSE) e [NOTICE](Anonimizador-main/NOTICE) originais foram preservados.

Este repositório é um trabalho independente de avaliação de segurança e não é a distribuição oficial da biblioteca.

**Finalidade:** pesquisa, testes de regressão, auditoria defensiva e melhoria da proteção de dados.
