# idfm-connector

Connecteur qui interroge périodiquement l'API temps réel d'Île-de-France Mobilités (PRIM/SIRI) pour récupérer les prochains départs sur des lignes configurables, et publie les résultats sur un broker MQTT.

## Fonctionnalités

- Interrogation de l'API SIRI StopMonitoring d'IDFM
- Filtrage par ligne et par arrêt
- Publication MQTT avec le format JSON minimaliste (temps d'attente en minutes)
- Authentification MQTT optionnelle (username/password)
- Gestion des reconnexions MQTT automatique
- Arrêt propre sur SIGINT / SIGTERM

## Prérequis

### Système (Ubuntu/Debian)

```bash
sudo apt-get install -y \
  libcurl4-openssl-dev \
  nlohmann-json3-dev \
  libpaho-mqtt-dev \
  libpaho-mqttpp-dev \
  cmake build-essential
```

### Clé API PRIM

Créer un compte sur [prim.iledefrance-mobilites.fr](https://prim.iledefrance-mobilites.fr) et générer une clé API.

## Compilation

```bash
mkdir build && cd build
cmake .. -G "Unix Makefiles"
cmake --build . -- -j$(nproc)
```

Le binaire est généré dans `build/idfm-connector`.

## Configuration

Copier l'exemple et renseigner les valeurs :

```bash
cp config.json.example config.json
```

### Trouver l'identifiant d'un arrêt

Depuis mars 2025, les données SNCF nécessitent le format **zone d'arrêt** (`StopArea`) :

1. Aller sur [data.iledefrance-mobilites.fr/explore/dataset/arrets](https://data.iledefrance-mobilites.fr/explore/dataset/arrets/custom/)
2. Rechercher le nom de la gare
3. Relever le champ `ZdA_ID` → utiliser `STIF:StopArea:SP:<ZdA_ID>:`

### Trouver l'identifiant d'une ligne

| Ligne       | LineRef                |
|-------------|------------------------|
| RER B       | `STIF:Line::C01743:`   |
| RER C       | `STIF:Line::C01727:`   |

Pour les autres lignes : [data.iledefrance-mobilites.fr/explore/dataset/referentiel-des-lignes](https://data.iledefrance-mobilites.fr/explore/dataset/referentiel-des-lignes/)

### Exemple de configuration

```json
{
  "api_key": "VOTRE_CLE_API_PRIM",
  "poll_interval_seconds": 60,
  "mqtt": {
    "broker_url": "tcp://localhost:1883",
    "client_id": "idfm-connector",
    "username": "",
    "password": "",
    "qos": 0,
    "retain": false
  },
  "lines": [
    {
      "name": "RER B",
      "line_ref": "STIF:Line::C01743:",
      "stop_ref": "STIF:StopArea:SP:59892:",
      "mqtt_topic": "idfm/massy-palaiseau/rer-b",
      "max_departures": 5
    }
  ]
}
```

## Utilisation

```bash
./build/idfm-connector config.json
```

Le chemin vers `config.json` est optionnel ; par défaut le programme cherche `config.json` dans le répertoire courant.

## Format des messages MQTT

Chaque ligne publie sur son topic configuré. Exemple sur `idfm/massy-palaiseau/rer-b` :

```json
{
  "departures": [
    { "destination": "Aéroport CDG 2",          "wait_min": 3  },
    { "destination": "Saint-Rémy-lès-Chevreuse", "wait_min": 9  },
    { "destination": "Aéroport CDG 2",          "wait_min": 18 }
  ],
  "updated_at": "2026-05-02T18:30:00Z"
}
```

`wait_min` est le nombre de minutes avant le départ (0 = à quai, valeurs négatives filtrées).

## Ajouter une ligne

Ajouter une entrée dans le tableau `lines` de `config.json` sans recompiler :

```json
{
  "name": "Transilien V",
  "line_ref": "STIF:Line::C02789:",
  "stop_ref": "STIF:StopArea:SP:59892:",
  "mqtt_topic": "idfm/massy-palaiseau/transilien-v",
  "max_departures": 5
}
```

## Modifier les quotas d'appels API

Visiter l'url https://prim.iledefrance-mobilites.fr/fr/ma-consommation-api en étant connecter et cliquer sur le bouton "Augmenter le quota sur cette API" pour l'API en question. "Prochains passages (plateforme Île-de-France Mobilités) - requête unitaire" dans le cas actuel.
