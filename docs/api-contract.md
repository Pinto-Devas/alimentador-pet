# Contrato da API - Alimentador Automático de PET

Este documento define os endpoints que o ESP32 deverá disponibilizar para a página web do Alimentador Automático de PET.

A página web será usada pelo tutor para consultar, cadastrar, alterar, remover e salvar horários de alimentação. No modo real, ela será hospedada pelo próprio ESP32 e se comunicará com endpoints HTTP locais.

---

## 1. Visão geral da comunicação

A página web será hospedada pelo próprio ESP32.

O navegador acessará:

```text
http://IP_DO_ESP32/
```

ou, em modo Access Point:

```text
http://192.168.4.1/
```

A página chamará endpoints locais do ESP32, como:

```text
/api/status
/api/schedules
/api/feed-now
```

---

## 2. Endpoints previstos

```text
GET  /api/status
GET  /api/schedules
POST /api/schedules
POST /api/feed-now
```

---

## 3. GET /api/status

Consulta o estado atual do alimentador.

Este endpoint será usado pela página para exibir informações como hora atual, estado do sistema, próxima alimentação, estado do Wi-Fi e validade do RTC.

### Resposta de sucesso

```json
{
  "ok": true,
  "state": "Aguardando próximo horário",
  "currentTime": "14:32:10",
  "nextFeed": "18:30",
  "wifi": true,
  "rtcValid": true
}
```

### Campos da resposta

* `ok`: indica se a resposta foi bem-sucedida.
* `state`: estado atual do sistema.
* `currentTime`: hora atual lida pelo RTC DS3231 ou simulada.
* `nextFeed`: próximo horário de alimentação calculado pelo sistema.
* `wifi`: indica se o ESP32 está conectado ao Wi-Fi.
* `rtcValid`: indica se o RTC DS3231 está funcionando corretamente.

### Possíveis valores de `state`

```text
Aguardando agenda
Aguardando próximo horário
Alimentando manualmente
Alimentando automaticamente
Operando em bateria
Erro crítico
RTC indisponível
Wi-Fi desconectado
```

---

## 4. GET /api/schedules

Consulta a agenda salva no ESP32.

Este endpoint será chamado quando a página abrir, para carregar os horários já cadastrados na memória do microcontrolador.

### Resposta de sucesso

```json
{
  "ok": true,
  "schedules": [
    {
      "time": "08:00",
      "durationSec": 6,
      "enabled": true
    },
    {
      "time": "18:30",
      "durationSec": 6,
      "enabled": true
    }
  ]
}
```

### Campos da agenda

* `time`: horário da alimentação no formato `HH:MM`.
* `durationSec`: tempo de acionamento do motor, em segundos.
* `enabled`: indica se aquele horário está ativo ou inativo.

---

## 5. POST /api/schedules

Envia uma nova agenda para o ESP32.

Este endpoint será chamado quando o usuário clicar no botão “Salvar agenda”.

O ESP32 deverá receber a lista de horários, validar os dados, salvar na memória não volátil e atualizar a agenda ativa do sistema.

### Payload enviado pela página

```json
{
  "schedules": [
    {
      "time": "08:00",
      "durationSec": 6,
      "enabled": true
    },
    {
      "time": "18:30",
      "durationSec": 6,
      "enabled": true
    }
  ]
}
```

### Resposta de sucesso

```json
{
  "ok": true,
  "message": "Agenda salva e aplicada",
  "count": 2
}
```

### Resposta de erro

```json
{
  "ok": false,
  "error": "Horário duplicado: 08:00"
}
```

---

## 6. POST /api/feed-now

Solicita alimentação manual imediata.

Este endpoint será chamado quando o usuário clicar no botão “Alimentar agora”.

No firmware real, o ESP32 deverá verificar se o sistema está em condição segura antes de acionar o motor.

### Resposta de sucesso

```json
{
  "ok": true,
  "message": "Alimentação manual iniciada"
}
```

### Resposta de erro

```json
{
  "ok": false,
  "error": "Sistema em erro crítico. Comando recusado."
}
```

---

## 7. Regras de validação da agenda

O ESP32 deve revalidar todos os dados recebidos da página.

A validação no navegador melhora a experiência do usuário, mas não substitui a validação no firmware.

Regras mínimas:

```text
[ ] O campo schedules deve existir
[ ] schedules deve ser uma lista
[ ] A lista pode ter no máximo 8 horários
[ ] Cada horário deve estar no formato HH:MM
[ ] A hora deve estar entre 00 e 23
[ ] O minuto deve estar entre 00 e 59
[ ] A duração deve estar entre 1 e 30 segundos
[ ] Não deve haver horários duplicados
[ ] Cada item deve ter o campo enabled
[ ] O ESP32 deve manter a agenda anterior caso a nova seja inválida
[ ] O ESP32 deve responder sempre em JSON
```

---

## 8. Regras de persistência

Quando uma nova agenda válida for recebida:

```text
[ ] Validar payload recebido
[ ] Rejeitar payload inválido
[ ] Preservar agenda anterior em caso de erro
[ ] Salvar agenda válida na memória não volátil
[ ] Atualizar agenda ativa do sistema
[ ] Confirmar aplicação ao usuário
```

A agenda deve sobreviver a reinicializações do ESP32.

---

## 9. Regras de segurança operacional

O ESP32 não deve acionar o motor em situações inseguras.

O comando de alimentação manual deve ser recusado quando:

```text
[ ] O sistema estiver em erro crítico
[ ] O RTC estiver inválido, caso o projeto decida bloquear operação sem RTC
[ ] Já houver alimentação em andamento
[ ] A bateria estiver abaixo do limite seguro
[ ] O relé ou motor estiver em falha
```

---

## 10. Exemplo de fluxo completo

### Consulta inicial

```text
1. Usuário abre a página no navegador
2. Página chama GET /api/schedules
3. ESP32 retorna horários salvos
4. Página chama GET /api/status
5. ESP32 retorna hora atual, estado e próxima alimentação
```

### Salvamento de agenda

```text
1. Usuário adiciona horários na interface
2. Página valida duplicidade e duração
3. Usuário clica em Salvar agenda
4. Página envia POST /api/schedules
5. ESP32 revalida a agenda
6. ESP32 salva na memória não volátil
7. ESP32 atualiza agenda ativa
8. ESP32 retorna confirmação em JSON
```

### Alimentação manual

```text
1. Usuário clica em Alimentar agora
2. Página envia POST /api/feed-now
3. ESP32 verifica se está em condição segura
4. ESP32 aciona o motor pelo tempo configurado
5. ESP32 desliga o motor
6. ESP32 retorna confirmação
```

---

## 11. Observação importante

O ESP32 deve ser a fonte final de verdade.

A página web pode validar dados para evitar erros do usuário, mas o firmware precisa revalidar tudo antes de salvar ou acionar o motor.
