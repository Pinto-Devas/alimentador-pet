# Alimentador Automático de PET

Projeto desenvolvido para a disciplina **PMR3402 - Sistemas Embarcados**.

O sistema consiste em um alimentador automático de PET controlado por um **ESP32**, com interface web local, cadastro remoto de horários, acionamento manual, acionamento automático por agenda, RTC DS3231 e controle de motor DC 12 V por módulo relé.

## Funcionalidades implementadas

* Interface web hospedada pelo próprio ESP32.
* Cadastro, remoção, ativação e desativação de horários de alimentação.
* Persistência da agenda em memória não volátil do ESP32 usando `Preferences/NVS`.
* Leitura de data e hora real por RTC DS3231.
* Alimentação automática baseada na agenda salva.
* Alimentação manual pelo website.
* Alimentação manual por push button físico.
* Controle de relé/motor via GPIO 26.
* Botão físico no GPIO 27 com debounce e lockout.
* Limite de até 8 horários cadastrados.
* Duração configurável entre 1 e 60 segundos.
* Tempo padrão de alimentação manual: 30 segundos.
* Organização da lógica interna com FreeRTOS.

## Arquitetura de software

A versão final do firmware utiliza FreeRTOS para separar as principais rotinas do sistema:

* `TaskScheduler`: verifica periodicamente a agenda usando o RTC DS3231.
* `TaskButton`: lê o botão físico com debounce.
* `TaskFeeding`: centraliza o acionamento do relé e do motor.
* `feedingQueue`: fila FreeRTOS usada para receber comandos de alimentação.
* `stateMutex` e `rtcMutex`: mutexes usados para proteger estado compartilhado e acesso ao RTC.

O servidor web assíncrono mantém a comunicação com a interface por meio de uma API REST local.

## Endpoints principais

```text
GET  /api/status
GET  /api/schedules
POST /api/schedules
POST /api/feed-now
```

## Hardware utilizado

* ESP32 DevKit
* RTC DS3231
* Módulo relé
* Motor DC 12 V / dispenser
* Push button
* Fonte 12 V
* Bateria 12 V
* Redutor de tensão 12 V para 5 V
* Ponte de diodos para comutação automática entre fonte e bateria

## Ligações principais

```text
ESP32 GPIO 26 -> IN do módulo relé
ESP32 GPIO 27 -> Push button
ESP32 GPIO 21 -> SDA do RTC DS3231
ESP32 GPIO 22 -> SCL do RTC DS3231
Redutor 5 V   -> Vin do ESP32
Relé COM/NO   -> chaveamento do motor 12 V
```

## Como compilar

O projeto do firmware está na pasta:

```text
firmware/
```

Abra essa pasta no VS Code com PlatformIO instalado.

No PlatformIO, execute:

```text
Project Tasks > esp32dev > General > Build
```

## Como gravar no ESP32

Com o ESP32 conectado ao computador:

```text
Project Tasks > esp32dev > General > Upload
```

Para enviar os arquivos da interface web ao LittleFS:

```text
Project Tasks > esp32dev > Platform > Upload Filesystem Image
```

## Acesso à interface

Após ligar o ESP32, o sistema pode operar em modo Access Point.

Rede padrão:

```text
SSID: AlimentadorPET
Senha: alimentador123
Endereço: http://192.168.4.1/
```

## Observações finais

A lógica de energia entre fonte 12 V e bateria foi implementada fisicamente por comutação automática com diodos. Nesta versão final, o campo de energia exibido na interface permanece estático como “Rede elétrica”.

As etapas de robustez avançada e leitura digital do estado da fonte/bateria foram adiadas para trabalhos futuros.
