# Checklist de Integração com ESP32

Este checklist deve ser usado quando o ESP32 estiver em mãos.

O objetivo é testar a integração real entre:

```text
Página web
ESP32
API HTTP local
Memória não volátil
Futura integração com RTC, relé e motor
```

---

## 1. Preparação física

```text
[ ] ESP32 em mãos
[ ] Cabo USB com transferência de dados
[ ] Placa conectada ao computador
[ ] LED da placa acendeu
[ ] Porta COM apareceu no Gerenciador de Dispositivos
[ ] Número da porta COM anotado: COM____
```

Se a porta COM não aparecer:

```text
[ ] Testar outro cabo USB
[ ] Testar outra porta USB
[ ] Verificar se precisa de driver CP210x ou CH340/CH341
```

---

## 2. Confirmar modelo da placa

Verificar o texto impresso na placa:

```text
[ ] ESP32 DevKit V1
[ ] DOIT ESP32 DEVKIT V1
[ ] ESP32-WROOM-32
[ ] NodeMCU-32S
[ ] Outro: ______________________
```

Configuração provisória atual no `platformio.ini`:

```ini
board = esp32dev
```

Se a placa for um ESP32 DevKit comum, provavelmente esta configuração poderá ser mantida.

---

## 3. Configurar Wi-Fi no firmware

Abrir:

```text
firmware/src/main.cpp
```

Editar:

```cpp
const char *WIFI_SSID = "SEU_WIFI";
const char *WIFI_PASSWORD = "SUA_SENHA";
```

Substituir por:

```cpp
const char *WIFI_SSID = "NOME_DA_REDE";
const char *WIFI_PASSWORD = "SENHA_DA_REDE";
```

Preferir rede Wi-Fi 2.4 GHz.

Checklist:

```text
[ ] SSID editado
[ ] Senha editada
[ ] Arquivo salvo
```

---

## 4. Compilar firmware

No VS Code:

```text
PlatformIO > Project Tasks > esp32dev > General > Build
```

Resultado esperado:

```text
[SUCCESS]
```

Checklist:

```text
[ ] Build executado
[ ] Compilou sem erro
```

---

## 5. Fazer upload do firmware

Com o ESP32 conectado:

```text
PlatformIO > Project Tasks > esp32dev > General > Upload
```

Resultado esperado:

```text
[SUCCESS]
```

Checklist:

```text
[ ] Upload executado
[ ] Firmware enviado para ESP32
[ ] Sem erro de porta COM
[ ] Sem erro de boot/upload
```

Se falhar:

```text
[ ] Segurar botão BOOT durante o início do upload
[ ] Soltar BOOT quando começar a escrever na flash
[ ] Testar outra porta USB
[ ] Testar outro cabo USB
[ ] Fechar o Serial Monitor antes do upload
```

---

## 6. Enviar arquivos da página para o ESP32

Depois do firmware, enviar a pasta `data` para o sistema de arquivos LittleFS.

No VS Code:

```text
PlatformIO > Project Tasks > esp32dev > Platform > Upload Filesystem Image
```

Resultado esperado:

```text
[SUCCESS]
```

Checklist:

```text
[ ] Upload Filesystem Image executado
[ ] index.html enviado
[ ] style.css enviado
[ ] app.js enviado
```

---

## 7. Abrir monitor serial

No VS Code:

```text
PlatformIO > Project Tasks > esp32dev > General > Monitor
```

Velocidade esperada:

```text
115200
```

Mensagens esperadas:

```text
Inicializando Alimentador Automático de PET...
LittleFS montado com sucesso.
Agenda carregada:
Wi-Fi conectado.
IP do ESP32: xxx.xxx.xxx.xxx
Servidor HTTP iniciado.
```

Ou, se o Wi-Fi falhar:

```text
Falha ao conectar no Wi-Fi.
Iniciando modo Access Point...
SSID do AP: AlimentadorPET
Senha do AP: alimentador123
IP do AP: 192.168.4.1
```

Checklist:

```text
[ ] Monitor abriu
[ ] Mensagens apareceram
[ ] IP do ESP32 identificado
[ ] IP anotado: ______________________
```

---

## 8. Abrir página servida pelo ESP32

No navegador, acessar:

```text
http://IP_DO_ESP32/
```

Exemplo:

```text
http://192.168.0.50/
```

Se estiver em modo Access Point:

```text
1. Conectar o computador/celular na rede AlimentadorPET
2. Senha: alimentador123
3. Abrir http://192.168.4.1/
```

Checklist:

```text
[ ] Página abriu pelo IP do ESP32
[ ] Visual carregou corretamente
[ ] style.css carregou
[ ] app.js carregou
[ ] Modo usado pela página é ESP32, não mock
```

---

## 9. Testar API no navegador

Abrir no navegador:

```text
http://IP_DO_ESP32/api/status
```

Resultado esperado:

```json
{
  "ok": true,
  "state": "Aguardando agenda",
  "currentTime": "00:00:10",
  "nextFeed": "--:--",
  "wifi": true,
  "rtcValid": true,
  "powerMode": "Rede elétrica"
}
```

Depois abrir:

```text
http://IP_DO_ESP32/api/schedules
```

Resultado esperado:

```json
{
  "schedules": []
}
```

Checklist:

```text
[ ] /api/status respondeu JSON
[ ] /api/schedules respondeu JSON
[ ] Não apareceu erro 404
[ ] Não apareceu erro de CORS
```

---

## 10. Testar salvamento pela página

Na página web:

```text
[ ] Adicionar horário 08:00
[ ] Duração 6 segundos
[ ] Clicar em Salvar agenda
[ ] Confirmar mensagem de sucesso
```

Depois abrir:

```text
http://IP_DO_ESP32/api/schedules
```

Resultado esperado:

```json
{
  "schedules": [
    {
      "time": "08:00",
      "durationSec": 6,
      "enabled": true
    }
  ]
}
```

Checklist:

```text
[ ] Horário salvo pela página
[ ] GET /api/schedules mostrou o horário salvo
[ ] Payload bate com o contrato da API
```

---

## 11. Testar persistência após reset

Com uma agenda salva:

```text
[ ] Pressionar botão RESET/EN do ESP32
[ ] Esperar reiniciar
[ ] Abrir novamente a página
[ ] Consultar /api/schedules
```

Resultado esperado:

```text
[ ] Agenda continua salva
```

Isso valida a persistência em memória não volátil.

---

## 12. Testar alimentação manual pela página

Na página:

```text
[ ] Clicar em Alimentar agora
[ ] Verificar mensagem de sucesso
[ ] Verificar monitor serial
```

Mensagem esperada no Serial Monitor:

```text
Alimentação manual iniciada.
Aqui futuramente o relé/motor será acionado.
```

Checklist:

```text
[ ] Botão Alimentar agora enviou POST /api/feed-now
[ ] ESP32 respondeu sucesso
[ ] Monitor serial registrou o comando
```

---

## 13. Problemas prováveis e correções

### Página não abre pelo IP

```text
[ ] Confirmar se computador/celular está na mesma rede do ESP32
[ ] Conferir IP no Serial Monitor
[ ] Testar modo Access Point
[ ] Reiniciar ESP32
```

### Página abre sem estilo

```text
[ ] Verificar se Upload Filesystem Image foi feito
[ ] Confirmar se firmware/data contém style.css
[ ] Reenviar filesystem
```

### Botões não funcionam

```text
[ ] Verificar se app.js foi enviado no filesystem
[ ] Abrir console do navegador
[ ] Conferir erro de JavaScript
[ ] Reenviar filesystem
```

### POST /api/schedules falha

```text
[ ] Verificar JSON no painel de integração
[ ] Verificar se endpoint existe
[ ] Verificar monitor serial
[ ] Testar com apenas um horário
```

### Upload falha

```text
[ ] Conferir cabo USB
[ ] Conferir porta COM
[ ] Segurar BOOT durante início do upload
[ ] Fechar Serial Monitor antes de upload
```

---

## 14. Critério de sucesso da primeira integração

A primeira integração com ESP32 será considerada bem-sucedida quando:

```text
[ ] Firmware compilar
[ ] Firmware for enviado para o ESP32
[ ] Filesystem for enviado para o ESP32
[ ] Página abrir pelo IP do ESP32
[ ] /api/status responder
[ ] /api/schedules responder
[ ] Salvar agenda pela página funcionar
[ ] Agenda persistir após reset
[ ] Alimentar agora registrar comando no Serial Monitor
```

---

## 15. Próximas etapas depois da primeira integração

Após a API web funcionar no ESP32:

```text
[ ] Integrar RTC DS3231
[ ] Substituir hora simulada por hora real do RTC
[ ] Implementar cálculo real do próximo horário
[ ] Implementar tarefa de verificação da agenda
[ ] Integrar relé/motor
[ ] Implementar bloqueio contra disparo duplicado
[ ] Integrar botão físico
[ ] Testar acionamento programado real
[ ] Testar queda de energia/bateria
```
