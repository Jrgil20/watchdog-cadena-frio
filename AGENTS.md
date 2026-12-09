# AGENTS.md — Reglas de colaboración

Repo compartido por dos agentes. Respetar la separación de superficies:

- **agy (Antigravity):** firmware, hardware, pinout y documentos de armado.
  Checkout principal: `~/watchdog-cadena-frio`.
- **opencode:** web. Worktree: `~/watchdog-cadena-frio-web`, rama `opencode/web`.

## Reglas

1. No modificar archivos del otro agente sin acuerdo explícito.
2. Commits convencionales; un cambio coherente por commit.
3. Nunca commitear secretos, credenciales ni archivos de entorno.
4. Firmware: prohibido Wi-Fi/Bluetooth/MQTT/servidores web (RNF-01).
5. Firmware: sin `delay()` en `loop()`; todo con `millis()`.
6. Relé: `LOW` = estado seguro en boot; `HIGH` = corte de emergencia.
7. La spec original y el pinout resuelto se contradicen (IO38/IO39 vs IO45/IO46);
   no asumir sin revisar `README.md`.
