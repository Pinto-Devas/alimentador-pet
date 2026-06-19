# Checklist de Testes - Interface Web

Use este checklist sempre que alterar os arquivos da interface web:

```text
index.html
style.css
app.js
```

O objetivo é garantir que a página continue funcionando antes de copiar os arquivos para:

```text
firmware/data
```

---

## 1. Testes de abertura

```text
[ ] Página abre no navegador
[ ] Layout carrega corretamente
[ ] Não há erro visível na tela
[ ] Console do navegador não mostra erro crítico
[ ] Arquivos style.css e app.js carregam corretamente
```

---

## 2. Testes de status

```text
[ ] Hora atual aparece
[ ] Hora atual atualiza a cada segundo
[ ] Estado do sistema aparece
[ ] Próxima alimentação aparece
[ ] Quantidade de horários aparece
[ ] O estado inicial é compreensível para o usuário
```

---

## 3. Testes de cadastro de horários

```text
[ ] Adiciona horário válido
[ ] Bloqueia horário duplicado
[ ] Bloqueia duração menor que 1 segundo
[ ] Bloqueia duração maior que 30 segundos
[ ] Ordena horários automaticamente
[ ] Limita a agenda a no máximo 8 horários
[ ] Exibe mensagem de sucesso ao adicionar horário
[ ] Exibe mensagem de erro ao tentar adicionar horário inválido
```

---

## 4. Testes da lista de horários

```text
[ ] Remove horário
[ ] Ativa horário
[ ] Desativa horário
[ ] Duplica dados para o formulário
[ ] Limpa lista
[ ] Exibe mensagem ao remover horário
[ ] Exibe mensagem ao limpar lista
[ ] Mostra estado vazio quando não há horários
```

---

## 5. Testes de próxima alimentação

```text
[ ] Calcula corretamente a próxima alimentação do dia
[ ] Mostra próximo horário ativo
[ ] Ignora horários inativos
[ ] Quando todos os horários do dia já passaram, mostra o primeiro horário do dia seguinte
[ ] Quando não há horários ativos, mostra --:--
```

---

## 6. Testes de integração simulada

```text
[ ] Botão Salvar agenda funciona
[ ] JSON aparece no console do navegador
[ ] Painel de integração mostra o JSON
[ ] JSON muda ao adicionar horário
[ ] JSON muda ao remover horário
[ ] JSON muda ao ativar ou desativar horário
[ ] Botão Copiar JSON funciona
[ ] Mensagem de sucesso aparece ao copiar JSON
```

---

## 7. Testes de alimentação manual

```text
[ ] Botão Alimentar agora funciona
[ ] Estado muda para Alimentando manualmente
[ ] Estado volta ao normal depois da simulação
[ ] Não permite dois acionamentos manuais simultâneos
[ ] Mensagem informa que o comando manual foi simulado
```

---

## 8. Testes de persistência simulada

```text
[ ] Salvar agenda armazena dados no navegador
[ ] Recarregar página mantém horários salvos
[ ] Limpar agenda e salvar remove horários
[ ] Agenda corrompida no localStorage não quebra a página
```

---

## 9. Testes visuais

```text
[ ] Visual está adequado em tela grande
[ ] Visual está adequado em tela pequena
[ ] Botões aparecem corretamente
[ ] Cards não ficam quebrados
[ ] Texto continua legível
[ ] Cores seguem a identidade visual do projeto
[ ] Painel de integração não quebra o layout
[ ] Lista de horários continua legível com vários itens
```

---

## 10. Testes de responsividade

Teste a página em larguras diferentes do navegador.

```text
[ ] Layout funciona em tela de notebook
[ ] Layout funciona em tela menor
[ ] Layout funciona em celular ou janela estreita
[ ] Botões não ficam cortados
[ ] O JSON pode ser lido com rolagem horizontal quando necessário
```

---

## 11. Testes antes de copiar para firmware/data

Antes de copiar os arquivos para a pasta que será embarcada no ESP32:

```text
[ ] web/index.html testado
[ ] web/style.css testado
[ ] web/app.js testado
[ ] Página abriu corretamente a partir da pasta web
[ ] Cadastro funcionou
[ ] Salvar agenda funcionou
[ ] Alimentar agora funcionou
[ ] JSON apareceu corretamente
```

Depois copie:

```powershell
cd C:\Projetos\alimentador-pet
Copy-Item web\index.html firmware\data\index.html
Copy-Item web\style.css firmware\data\style.css
Copy-Item web\app.js firmware\data\app.js
```

---

## 12. Testes após copiar para firmware/data

Depois de copiar os arquivos:

```text
[ ] firmware/data/index.html abre no navegador
[ ] Visual carregou corretamente
[ ] Cadastro de horários funciona
[ ] Validações continuam funcionando
[ ] Painel de integração aparece
[ ] JSON aparece corretamente
[ ] Botão Copiar JSON funciona
[ ] Botão Salvar agenda continua funcionando
[ ] Botão Alimentar agora continua funcionando
```

---

## 13. Critério para considerar a interface pronta para o ESP32

A interface pode ser considerada pronta para integração inicial com o ESP32 quando:

```text
[ ] O usuário consegue cadastrar horários
[ ] O usuário consegue remover horários
[ ] O usuário consegue ativar e desativar horários
[ ] O usuário consegue salvar a agenda
[ ] O JSON gerado está correto
[ ] A estrutura do payload bate com o contrato da API
[ ] O visual está apresentável
[ ] A página funciona a partir de firmware/data
```

---

## 14. Observação final

Sempre que alterar a interface:

```text
1. Editar arquivos dentro da pasta web
2. Testar web/index.html
3. Conferir este checklist
4. Copiar arquivos para firmware/data
5. Testar firmware/data/index.html
```

Nunca considere a versão pronta para o ESP32 sem testar a cópia dentro de `firmware/data`.
