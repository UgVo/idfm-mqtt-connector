# Spécification technique — idfm-connector

## 1. Vue d'ensemble

`idfm-connector` est un démon C++20 qui interroge périodiquement l'API **SIRI StopMonitoring** de la plateforme PRIM d'Île-de-France Mobilités, et publie les prochains départs sur un broker **MQTT**.

### Flux de données

```
┌─────────────────────────────────────────────────────────────────┐
│                         idfm-connector                          │
│                                                                 │
│  config.json ──► load_config()                                  │
│                       │                                         │
│                        ▼                                        │
│              ┌─────────────────┐    HTTP GET + apikey header    │
│              │   ApiClient     │ ──────────────────────────────►│──► PRIM API
│              │  (libcurl)      │ ◄──────────────────────────────│    (SIRI JSON)
│              └────────┬────────┘                                │
│                       │ std::vector<Departure>                  │
│                        ▼                                        │
│              ┌─────────────────┐    TCP / MQTT 3.1.1            │
│              │  MqttPublisher  │ ──────────────────────────────►│──► Broker MQTT
│              │  (paho-mqttpp3) │    topic + payload JSON        │
│              └─────────────────┘                                │
└─────────────────────────────────────────────────────────────────┘
```

Le programme boucle avec une période configurable (défaut : 60 s). Chaque itération traite séquentiellement toutes les lignes configurées.

---

## 2. Architecture des composants

### 2.1 `src/types.hpp`

Structures de données partagées entre composants.

| Type | Rôle |
|---|---|
| `LineConfig` | Paramètres d'une ligne : nom, `line_ref`, `stop_ref`, topic MQTT, max départs |
| `Departure` | Un départ : destination (string) + `wait_minutes` (int) |
| `LineStatus` | Résultat d'une interrogation : nom ligne, liste de départs, horodatage |

### 2.2 `src/config.hpp`

Chargement de la configuration depuis un fichier JSON. Fonction `load_config(path)` retourne un `AppConfig`. Toutes les erreurs de parsing lèvent `std::runtime_error`.

| Struct | Champs notables |
|---|---|
| `AppConfig` | `api_key`, `api_base_url`, `poll_interval_seconds`, `lines[]` |
| `MqttConfig` | `broker_url`, `client_id`, `username`, `password`, `qos`, `retain` |

### 2.3 `src/api_client.hpp/.cpp`

Responsabilités :
- Initialisation/nettoyage de libcurl (RAII via constructeur/destructeur)
- Construction de l'URL SIRI StopMonitoring
- Requête HTTP GET avec header `apikey`
- Parsing de la réponse JSON SIRI
- Calcul du temps d'attente en minutes

**Gestion des erreurs :** toute exception dans `fetch_departures()` est catchée et loguée sur stderr ; la fonction retourne un vecteur vide, ce qui permet à la boucle principale de continuer.

### 2.4 `src/mqtt_publisher.hpp/.cpp`

Responsabilités :
- Connexion au broker à la construction (avec reconnexion automatique)
- Déconnexion propre au destructeur
- Sérialisation d'un `LineStatus` en JSON
- Publication sur le topic configuré

### 2.5 `src/main.cpp`

- Chargement de la config
- Instanciation d'`ApiClient` et `MqttPublisher`
- Gestion des signaux SIGINT / SIGTERM via un flag atomique `g_running`
- Boucle de polling calée sur `std::chrono::steady_clock` pour éviter la dérive temporelle

---

## 3. Interface API PRIM SIRI

### Endpoint

```
GET https://prim.iledefrance-mobilites.fr/marketplace/stop-monitoring
```

### Headers requis

| Header | Valeur |
|---|---|
| `apikey` | Clé API PRIM |
| `Accept` | `application/json` |

### Paramètres de requête

| Paramètre | Format | Description |
|---|---|---|
| `MonitoringRef` | `STIF:StopArea:SP:<id>:` | Zone d'arrêt (obligatoire depuis mars 2025 pour SNCF) |
| `LineRef` | `STIF:Line::<id>:` | Filtre par ligne (optionnel) |

### Structure de la réponse JSON (chemin vers les départs)

```
Siri
└── ServiceDelivery
    └── StopMonitoringDelivery[0]
        └── MonitoredStopVisit[]
            └── MonitoredVehicleJourney
                ├── DestinationName[0].value       → destination
                └── MonitoredCall
                    ├── ExpectedDepartureTime      → heure de départ (prioritaire)
                    └── AimedDepartureTime         → heure théorique (fallback)
```

### Parsing de l'horodatage

Format ISO 8601 : `2026-05-02T19:35:00+02:00`

Parsing via `strptime()` + `timegm()` (Linux). L'offset de fuseau horaire est extrait manuellement pour obtenir l'heure UTC, puis comparé à `time(nullptr)`. Le résultat est arrondi à la minute.

---

## 4. Format des messages MQTT

### Topics

Structure recommandée : `idfm/<nom-arrêt>/<ligne>`

Exemples :
- `idfm/massy-palaiseau/rer-b`
- `idfm/massy-palaiseau/rer-c`

### Payload (JSON, UTF-8)

```json
{
  "departures": [
    { "destination": "Aéroport CDG 2",          "wait_min": 3  },
    { "destination": "Saint-Rémy-lès-Chevreuse", "wait_min": 9  }
  ],
  "updated_at": "2026-05-02T18:30:00Z"
}
```

| Champ | Type | Description |
|---|---|---|
| `departures` | array | Liste triée par `wait_min` croissant, limitée à `max_departures` |
| `departures[].destination` | string | Nom du terminus |
| `departures[].wait_min` | int | Minutes avant départ (0 = à quai, -1 = train en cours d'embarquement toléré) |
| `updated_at` | string | Horodatage UTC ISO 8601 de la dernière interrogation |

---

## 5. Schéma de configuration JSON

```jsonc
{
  "api_key": "string (obligatoire)",
  "api_base_url": "string (optionnel, défaut: https://prim.iledefrance-mobilites.fr/marketplace)",
  "poll_interval_seconds": "int (optionnel, défaut: 60)",
  "mqtt": {
    "broker_url": "string (obligatoire) — ex: tcp://localhost:1883 ou ssl://host:8883",
    "client_id":  "string (optionnel, défaut: idfm-connector)",
    "username":   "string (optionnel, vide = pas d'auth)",
    "password":   "string (optionnel)",
    "qos":        "int 0|1|2 (optionnel, défaut: 0)",
    "retain":     "bool (optionnel, défaut: false)"
  },
  "lines": [
    {
      "name":           "string — libellé affiché dans les logs",
      "line_ref":       "string — ex: STIF:Line::C01743:",
      "stop_ref":       "string — ex: STIF:StopArea:SP:59892:",
      "mqtt_topic":     "string — ex: idfm/massy-palaiseau/rer-b",
      "max_departures": "int (optionnel, défaut: 5)"
    }
  ]
}
```

---

## 6. Comportement en cas d'erreur

| Situation | Comportement |
|---|---|
| Fichier config absent / JSON invalide | Arrêt immédiat (exit code 1) |
| Échec connexion MQTT au démarrage | Arrêt immédiat (exception propagée) |
| Erreur réseau sur une requête PRIM | Log stderr, topic non publié pour cette itération, boucle continue |
| Réponse HTTP non-200 | Idem |
| JSON SIRI inattendu (champ manquant) | Exception catchée, log stderr, boucle continue |
| Perte de connexion MQTT | Reconnexion automatique (paho `set_automatic_reconnect`) |
| SIGINT / SIGTERM | Flag `g_running = false`, fin de l'itération en cours, arrêt propre |

---

## 7. Dépendances

| Bibliothèque | Version testée | Rôle |
|---|---|---|
| libcurl | 8.5.0 | Requêtes HTTP vers l'API PRIM |
| nlohmann/json | 3.11.3 | Parsing JSON (config + réponses SIRI) |
| paho-mqtt (C) | 1.3.13 | Couche transport MQTT |
| paho-mqttpp3 (C++) | 1.2.0 | API C++ async pour MQTT |

---

## 8. Extensions prévues

| Fonctionnalité | Notes |
|---|---|
| Transilien V | Ajouter l'entrée dans `config.json` une fois l'ID de ligne confirmé |
| Tram T12 (Massy Europe) | Idem — arrêt `STIF:StopArea:SP:<id_massy_europe>:` à trouver |
| TLS/SSL vers le broker | Changer `broker_url` en `ssl://...` — paho gère nativement |
| QoS 1 | Passer `"qos": 1` dans la config pour garantie de livraison |
