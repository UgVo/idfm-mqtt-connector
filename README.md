# idfm-connector

Connecteur qui interroge périodiquement l'API temps réel d'Île-de-France Mobilités (PRIM/SIRI) pour récupérer les prochains départs sur des lignes configurables, et publie les résultats sur un broker MQTT.

## Fonctionnalités

- Interrogation de l'API SIRI StopMonitoring d'IDFM
- Filtrage par ligne et par arrêt
- Séparation des départs par direction (gauche/droite) avec destinations configurables
- Filtrage des destinations indésirables
- Renommage optionnel de destinations
- Publication MQTT : toutes les lignes regroupées dans un seul message JSON
- Authentification MQTT optionnelle (username/password)
- Gestion des reconnexions MQTT automatique
- Arrêt propre sur SIGINT / SIGTERM

## Prérequis

### Clé API PRIM

Créer un compte sur [prim.iledefrance-mobilites.fr](https://prim.iledefrance-mobilites.fr) et générer une clé API.

### Système (compilation native, Ubuntu/Debian)

```bash
sudo apt-get install -y \
  libcurl4-openssl-dev \
  nlohmann-json3-dev \
  libpaho-mqtt-dev \
  libpaho-mqttpp-dev \
  cmake build-essential
```

## Compilation

```bash
mkdir build && cd build
cmake .. -G "Unix Makefiles"
cmake --build . -- -j$(nproc)
```

Le binaire est généré dans `build/idfm-connector`.

## Docker

L'image se construit en deux étapes (Paho MQTT compilé depuis les sources) :

```bash
# Build + lancement
docker compose up -d --build
```

Le fichier `docker-compose.yml` monte `./config.json` en lecture seule dans le conteneur.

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
| RER V       | `STIF:Line::C02711:`   |
| Tram 12     | `STIF:Line::C02529:`   |

Pour les autres lignes : [data.iledefrance-mobilites.fr/explore/dataset/referentiel-des-lignes](https://data.iledefrance-mobilites.fr/explore/dataset/referentiel-des-lignes/)

### Exemple de configuration

```json
{
  "api_key": "VOTRE_CLE_API_PRIM",
  "poll_interval_seconds": 60,
  "verbose": false,
  "mqtt": {
    "broker_url": "tcp://localhost:1883",
    "client_id": "idfm-connector",
    "username": "",
    "password": "",
    "topic": "/home/trains",
    "qos": 0,
    "retain": false
  },
  "lines": [
    {
      "name": "RER B",
      "stop_name": "Massy-Palaiseau",
      "line_ref": "STIF:Line::C01743:",
      "stop_ref": "STIF:StopArea:SP:58774:",
      "max_departures": 5,
      "destinations_right": [
        "Aéroport Charles de Gaulle 2 (Terminal 2)",
        "Châtelet Les Halles",
        "Mitry - Claye"
      ],
      "destinations_left": [
        "Saint-Rémy-lès-Chevreuse",
        "Orsay-Ville"
      ],
      "ignored_destinations": ["Massy-Palaiseau"],
      "remap_destination": [
        {"Aéroport Charles de Gaulle 2 (Terminal 2)": "Aéroport CDG T2"}
      ],
      "default_dir": "right"
    }
  ]
}
```

### Champs de configuration

#### Section `mqtt`

| Champ        | Requis | Description |
|--------------|--------|-------------|
| `broker_url` | ✓      | URL du broker (`tcp://host:port` ou `ssl://host:port`) |
| `topic`      | ✓      | Topic MQTT unique où publier l'ensemble des lignes |
| `client_id`  |        | Identifiant client MQTT (défaut : `idfm-connector`) |
| `username`   |        | Identifiant pour l'authentification MQTT |
| `password`   |        | Mot de passe pour l'authentification MQTT |
| `qos`        |        | Niveau QoS (défaut : `0`) |
| `retain`     |        | Activer le flag retain (défaut : `false`) |

#### Champs par ligne (`lines[]`)

| Champ                   | Requis | Description |
|-------------------------|--------|-------------|
| `name`                  | ✓      | Nom affiché de la ligne |
| `stop_name`             | ✓      | Nom affiché de l'arrêt |
| `line_ref`              | ✓      | Identifiant SIRI de la ligne |
| `stop_ref`              | ✓      | Identifiant SIRI de l'arrêt |
| `destinations_right`    | ✓      | Liste des destinations classées « droite » |
| `destinations_left`     | ✓      | Liste des destinations classées « gauche » |
| `ignored_destinations`  | ✓      | Destinations à exclure du message |
| `default_dir`           | ✓      | Direction par défaut pour les destinations non listées (`"right"` ou `"left"`) |
| `max_departures`        |        | Nombre maximum de prochains départs à récupérer (défaut : `5`) |
| `remap_destination`     |        | Liste d'objets `{"ancien nom": "nouveau nom"}` pour renommer des destinations |

## Utilisation

```bash
./build/idfm-connector config.json
```

Le chemin vers `config.json` est optionnel ; par défaut le programme cherche `config.json` dans le répertoire courant.

## Format des messages MQTT

Toutes les lignes configurées sont publiées dans un **seul message** sur le topic `mqtt.topic`. Le payload est un tableau JSON, un objet par ligne :

```json
[
  {
    "line_name": "RER B",
    "stop_name": "Massy-Palaiseau",
    "departures_left": [
      {"destination": "Saint-Rémy-lès-Chevreuse", "wait_min": [9, 24]}
    ],
    "departures_right": [
      {"destination": "Aéroport CDG T2",  "wait_min": [3, 18]},
      {"destination": "Châtelet Les Halles", "wait_min": [11]}
    ]
  },
  {
    "line_name": "RER C",
    "stop_name": "Massy-Palaiseau",
    "departures_left": [],
    "departures_right": [
      {"destination": "Versailles-Chantiers", "wait_min": [7]}
    ]
  }
]
```

- `wait_min` : tableau des minutes avant chaque prochain départ pour cette destination (0 = à quai, valeurs négatives filtrées)
- Les départs dont la destination figure dans `ignored_destinations` sont exclus
- Les destinations de `destinations_left` alimentent `departures_left` ; tout le reste va dans `departures_right` (ou inversement selon `default_dir`)

## Modifier les quotas d'appels API

Visiter l'url https://prim.iledefrance-mobilites.fr/fr/ma-consommation-api en étant connecté et cliquer sur le bouton "Augmenter le quota sur cette API" pour l'API en question. "Prochains passages (plateforme Île-de-France Mobilités) - requête unitaire" dans le cas actuel.
