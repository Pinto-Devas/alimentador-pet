# Log de Testes com ESP32

Use este arquivo para registrar os testes reais com a placa.

---

## Teste 1 - Primeiro build

Data:

Resultado:

```text
[X] Sucesso
[ ] Falha
```

Observações:

```text
```

---

## Teste 2 - Primeiro upload do firmware

Data:

Porta COM usada: 5

Resultado:

```text
[X] Sucesso
[ ] Falha
```

Erro, se houver:

```text
```

Correção aplicada:

```text
```

---

## Teste 3 - Upload do filesystem LittleFS

Data:

Resultado:

```text
[X] Sucesso
[ ] Falha
```

Observações:

```text
```

---

## Teste 4 - Primeiro acesso à página

Data:

IP usado: http://192.168.4.1/

```text
```

Resultado:

```text
[X] Página abriu
[ ] Página não abriu
[ ] Página abriu sem CSS
[ ] Página abriu sem JS
```

Observações:

```text
```

---

## Teste 5 - GET /api/status

URL testada:

```text
```

Resposta recebida: {"ok":true,"state":"Aguardando próximo horário","currentTime":"00:02:58","nextFeed":"06:30","wifi":false,"rtcValid":true,"powerMode":"Rede elétrica"}

```json
```

Resultado:

```text
[X] Sucesso
[ ] Falha
```

---

## Teste 6 - GET /api/schedules

URL testada:

```text
```

Resposta recebida: {"ok":true,"schedules":[{"time":"06:30","durationSec":10,"enabled":true},{"time":"08:30","durationSec":6,"enabled":true},{"time":"10:30","durationSec":10,"enabled":true},{"time":"14:30","durationSec":10,"enabled":true}]}

```json
```

Resultado:

```text
[X] Sucesso
[ ] Falha
```

---

## Teste 7 - POST /api/schedules pela página

Agenda enviada:

```json
```

Resultado:

```text
[X] Sucesso
[ ] Falha
```

Observações:

```text
```

---

## Teste 8 - Persistência após reset

Procedimento:

```text
1. Salvar agenda pela página
2. Resetar ESP32
3. Abrir /api/schedules
```

Resultado:

```text
[X] Agenda permaneceu salva
[ ] Agenda foi perdida
```

Observações:

```text
```

---

## Teste 9 - Alimentar agora

Resultado:

```text
[X] Página mostrou sucesso
[X] Serial Monitor registrou comando
[ ] Erro
```

Mensagem no Serial Monitor:

```text
```

---

## Resumo do estado da integração

```text
[X] API funcionando
[X] Página funcionando pelo ESP32
[X] Persistência funcionando
[X] Comando manual funcionando
[X] Pronto para integrar RTC
[X] Pronto para integrar relé/motor
```

---

## Teste 10 - Integração do RTC DS3231

Data:

Ligação usada:

```text
DS3231 VCC  -> 3V3 do ESP32
DS3231 GND  -> GND do ESP32
DS3231 SDA  -> GPIO 21 do ESP32
DS3231 SCL  -> GPIO 22 do ESP32
```

Objetivo do teste:

```text
Validar a comunicação I2C entre o ESP32 e o módulo RTC DS3231, substituir a hora simulada por leitura real do RTC e confirmar que o endpoint /api/status retorna data e hora reais.
```

Alterações realizadas no firmware:

```text
[X] Biblioteca RTClib adicionada ao platformio.ini
[X] Includes Wire.h e RTClib.h adicionados ao main.cpp
[X] Objeto RTC_DS3231 rtc criado
[X] Pinos I2C definidos:
    SDA = GPIO 21
    SCL = GPIO 22
[X] Função setupRtc() adicionada
[X] setupRtc() chamada dentro de setup()
[X] getCurrentTimeString() alterada para ler o RTC
[X] getCurrentDateString() criada
[X] /api/status atualizado para retornar currentDate
```

Resultado do build:

```text
[X] Build executado com sucesso
[ ] Build falhou
```

Resultado do upload:

```text
[X] Upload do firmware executado com sucesso
[ ] Upload do firmware falhou
```

Resultado no Serial Monitor:

```text
[X] RTC DS3231 encontrado
[X] Hora atual do RTC apareceu no Serial Monitor
[X] Servidor HTTP iniciou normalmente
[ ] RTC DS3231 não encontrado
```

Resposta de /api/status:

```json
```

Resultado da resposta de /api/status:

```text
[X] /api/status respondeu corretamente
[X] rtcValid = true
[X] currentTime apareceu
[X] currentDate apareceu
[X] powerMode continuou aparecendo
[X] state continuou aparecendo
[X] nextFeed continuou aparecendo
```

Resultado da página web:

```text
[X] Página continuou abrindo normalmente
[X] Salvar agenda continuou funcionando
[X] Alimentar agora continuou funcionando
[X] API real continuou respondendo
```

Conclusão do teste:

```text
A integração inicial do RTC DS3231 foi concluída com sucesso. O ESP32 conseguiu detectar o módulo via I2C, ler a hora real do RTC e retornar currentTime e currentDate no endpoint /api/status.

A página web continuou funcionando após a alteração do firmware, indicando que a integração do RTC não quebrou a API nem a interface já implementada.
```

Pendências após este teste:

```text
[ ] Fazer a página web exibir a hora real retornada pelo ESP32/RTC
[ ] Ajustar o cálculo de próxima alimentação usando a hora real do RTC
[ ] Implementar lógica de disparo automático baseada na agenda salva
[ ] Implementar bloqueio contra disparo duplicado no mesmo minuto
[ ] Integrar relé/motor posteriormente
```

Observações:

```text
```

---

## Teste 11 - Página exibindo hora real do ESP32/RTC

Data:

Objetivo:

```text
Fazer a interface web deixar de usar apenas a hora local do navegador e passar a exibir a hora e a data retornadas pelo endpoint /api/status do ESP32, que agora usa o RTC DS3231.
```

Alterações realizadas:

```text
[X] Campo Data do RTC adicionado ao index.html
[X] currentTime adicionado ao estado do app.js
[X] currentDate adicionado ao estado do app.js
[X] nextFeed adicionado ao estado do app.js
[X] currentDate adicionado ao objeto elements
[X] Função applyStatusResponse() criada
[X] loadInitialData() atualizado para usar applyStatusResponse()
[X] refreshStatus() atualizado para aplicar currentTime/currentDate vindos da API
[X] API mock atualizada para retornar currentTime e currentDate
[X] renderStatus() atualizado para exibir hora e data vindas do state
[X] Upload Filesystem Image executado
```

Resultado local em modo mock:

```text
[X] Página abriu localmente
[X] Hora apareceu
[X] Data apareceu
[X] Cadastro continuou funcionando
[X] Salvar agenda continuou funcionando
[X] Alimentar agora continuou funcionando
```

Resultado pelo ESP32:

```text
[X] Página abriu em http://192.168.4.1/
[X] Hora atual apareceu
[X] Data do RTC apareceu
[X] Hora da página bateu com currentTime de /api/status
[X] Data da página bateu com currentDate de /api/status
[X] Hora atualizou periodicamente
[X] Salvar agenda continuou funcionando
[X] Alimentar agora continuou funcionando
```

Resposta de /api/status usada para comparação:

```json
```

Conclusão:

```text
A interface web passou a exibir a data e a hora vindas do ESP32/RTC. A página continuou funcionando normalmente após a alteração, mantendo cadastro, salvamento de agenda e comando de alimentação manual.
```

Pendências após este teste:

```text
[ ] Implementar lógica de agenda usando a hora real do RTC
[ ] Calcular próximo horário no firmware de forma ordenada
[ ] Detectar coincidência entre horário atual e horário programado
[ ] Bloquear alimentação duplicada no mesmo minuto
[ ] Integrar relé/motor posteriormente
```

Observações:

```text
```

---

## Teste 12 - Lógica de agenda usando RTC real

Data:

Objetivo:

```text
Validar que o ESP32 consegue comparar a hora real do RTC DS3231 com a agenda salva pela página web e iniciar um ciclo automático simulado quando o horário programado é atingido.
```

Alterações realizadas no firmware:

```text
[X] Variáveis globais de controle do ciclo de alimentação adicionadas
[X] dateKeyFromRtc() criada
[X] timeStringToMinutes() criada
[X] currentRtcMinuteOfDay() criada
[X] calculateNextFeed() atualizado para usar hora real do RTC
[X] getSystemState() atualizado para diferenciar alimentação manual e automática
[X] startFeedingCycle() criada
[X] updateFeedingCycle() criada
[X] handleFeedNow() atualizado para usar ciclo simulado
[X] checkScheduledFeeding() criada
[X] loop() atualizado para verificar agenda e atualizar ciclo
```

Correção aplicada durante o build:

```text
[X] Foi identificado erro de múltiplas definições causado pelo arquivo de backup main-antes-5-2.cpp dentro da pasta src
[X] O arquivo de backup foi removido/movido para fora de src
[X] A pasta src ficou apenas com o arquivo main.cpp
[X] O projeto foi compilado novamente com sucesso
```

Resultado do build e upload:

```text
[X] Build executado com sucesso
[X] Upload do firmware executado com sucesso
[ ] Upload do firmware falhou
[ ] Build falhou
```

Teste realizado:

```text
Hora atual do RTC no início do teste:

Horário cadastrado:

Duração cadastrada:

Endereço da página usada:
http://192.168.4.1/
```

Resultado no Serial Monitor:

```text
```

Resultado da alimentação automática:

```text
[X] Horário programado foi detectado pelo RTC
[X] Ciclo automático iniciou no Serial Monitor
[X] Ciclo automático finalizou no Serial Monitor
[X] Ciclo não repetiu no mesmo minuto
```

Resultado da página web:

```text
[X] Página continuou abrindo normalmente
[X] Agenda salvou normalmente
[X] Agenda continuou sendo exibida pela página
[X] Alimentar agora continuou funcionando
```

Resultado geral:

```text
[X] Build com sucesso
[X] Upload com sucesso
[X] Página continua abrindo
[X] Agenda salva normalmente
[X] Horário programado detectado
[X] Ciclo automático iniciou no Serial
[X] Ciclo automático finalizou no Serial
[X] Não repetiu no mesmo minuto
[X] Alimentar agora continuou funcionando
```

Conclusão:

```text
A lógica de agenda usando RTC real foi validada com sucesso. O ESP32 conseguiu comparar a hora atual do RTC DS3231 com a agenda persistida, detectar o horário programado, iniciar um ciclo automático simulado e finalizar o ciclo após a duração configurada.

Também foi validado que o bloqueio contra repetição no mesmo minuto funcionou corretamente, evitando múltiplos disparos para o mesmo horário programado.

A interface web continuou funcionando normalmente após as alterações no firmware.
```

Pendências após este teste:

```text
[ ] Preparar GPIO seguro para acionamento futuro do relé
[ ] Definir pino do relé
[ ] Garantir que o relé fique desligado no boot
[ ] Integrar relé sem motor inicialmente
[ ] Testar acionamento do relé pelo comando Alimentar agora
[ ] Testar acionamento do relé por agenda
[ ] Integrar motor posteriormente
```

Observações:

```text
```
