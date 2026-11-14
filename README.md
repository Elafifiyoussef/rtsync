# librtsync — Bibliothèque de Synchronisation Temps Réel POSIX

[![C11](https://img.shields.io/badge/Language-C11-blue.svg)](https://en.cppreference.com/w/c/11)
[![POSIX Threads](https://img.shields.io/badge/API-POSIX_pthreads-green.svg)](https://pubs.opengroup.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

Projet académique réalisé dans le cadre du module **Systèmes Embarqués et Temps Réel (SETR)**  
**Filière :** Génie Informatique — Option Génie Logiciel (GI-GL, S5)  
**Établissement :** École Nationale des Sciences Appliquées d'Al-Hoceima (ENSAH) — 2026/2027  
**Enseignant :** Prof. Nabil KANNOUF  

---

## Sommaire
- [Présentation du Projet](#présentation-du-projet)
- [Primitives Implémentées](#primitives-implémentées)
- [Structure du Dépôt](#structure-du-dépôt)
- [Prérequis et Outils](#prérequis-et-outils)
- [Compilation et Exécution](#compilation-et-exécution)
  - [Utilisation du Makefile](#utilisation-du-makefile)
  - [Utilisation directe de CMake (Windows / Linux)](#utilisation-directe-de-cmake-windows--linux)
- [Validation](#validation)
- [Bancs d'Essai et Mesures Quantitatives](#bancs-dessai-et-mesures-quantitatives)
- [Choix Techniques et Conception Temps Réel](#choix-techniques-et-conception-temps-réel)
- [Limites Connues](#limites-connues)
- [Documentation Doxygen](#documentation-doxygen)

---

## Présentation du Projet

`librtsync` est une bibliothèque de synchronisation haut niveau pour systèmes embarqués et temps réel, ciblant Linux (glibc, avec `PREEMPT_RT` / Raspberry Pi comme cible visée) et compatible POSIX. Elle a été testée sous Ubuntu 24.04 (WSL2) et sous Windows (MinGW).

Elle encapsule et fiabilise les primitives système pour éliminer les risques classiques en temps réel dur et ferme :
- **Inversion de priorité** (via l'héritage de priorité *Priority Inheritance*, `PTHREAD_PRIO_INHERIT`).
- **Dérive d'horloge** et sauts temporels NTP (échéances calculées sur l'horloge monotone `CLOCK_MONOTONIC`).
- **Interblocages silencieux** (détection via `PTHREAD_MUTEX_ERRORCHECK`).
- **Famine des écrivains** (*Writer Starvation*) sur les structures de données partagées.

> Ces garanties sont pleinement effectives sous **Linux**. La version Windows/MinGW sert au développement et ne les offre pas toutes (voir [Limites Connues](#limites-connues)).

---

## Primitives Implémentées

| Module | Fichiers | Description et Caractéristiques Temps Réel |
| :--- | :--- | :--- |
| **Mutex PI** | `rtsync_mutex.h` | Verrou avec protocole d'héritage de priorité, vérification d'erreurs (`EDEADLK`, `EPERM`) et verrous temporisés. |
| **Sémaphore** | `rtsync_sem.h` | Sémaphore compteur (P/V) à capacité bornée (`EOVERFLOW`), attente limitée (`timedwait`) et suivi des threads bloqués. |
| **RWLock** | `rtsync_rwlock.h` | Verrou lecteur/rédacteur avec **priorité aux rédacteurs** : un rédacteur en attente bloque les nouveaux lecteurs. |
| **Barrière** | `rtsync_barrier.h` | Barrière cyclique réutilisable à réarmement automatique (compteur de cycles) et élection d'un leader (`RTSYNC_BARRIER_SERIAL`). |
| **File MPMC** | `rtsync_queue.h` | File de messages circulaire bornée producteur/consommateur, sans allocation après `create()`, avec fermeture contrôlée (*drain-on-close*). |
| **Pool de Threads** | `rtsync_pool.h` | Threads créés une seule fois, file de tâches interne, comptabilisation des tâches en vol (*in-flight*) et arrêt gracieux. |

Convention commune : chaque fonction renvoie `0` en cas de succès ou un code `errno` positif (la barrière renvoie en plus `RTSYNC_BARRIER_SERIAL` à un seul thread par cycle). Les délais sont des durées relatives en millisecondes (`RTSYNC_NO_WAIT`, `RTSYNC_WAIT_FOREVER`).

---

## Structure du Dépôt

```text
.
├── include/rtsync/       # En-têtes publics (API documentée Doxygen)
│   ├── rtsync.h          # En-tête parapluie
│   ├── rtsync_common.h   # Constantes communes (RTSYNC_WAIT_FOREVER, etc.)
│   ├── rtsync_mutex.h
│   ├── rtsync_sem.h
│   ├── rtsync_rwlock.h
│   ├── rtsync_barrier.h
│   ├── rtsync_queue.h
│   └── rtsync_pool.h
├── src/                  # Implémentation interne de la bibliothèque
│   ├── rtsync_internal.h # Helpers privés (mutex PI, horloges, échéances)
│   ├── rtsync_common.c
│   ├── rtsync_mutex.c
│   ├── rtsync_sem.c
│   ├── rtsync_rwlock.c
│   ├── rtsync_barrier.c
│   ├── rtsync_queue.c
│   └── rtsync_pool.c
├── tests/                # Suites de tests unitaires (7 suites)
│   ├── test_util.h       # Mini-framework de test (assertions atomiques, chronométrage)
│   ├── test_common.c
│   ├── test_mutex.c
│   ├── test_sem.c
│   ├── test_rwlock.c
│   ├── test_barrier.c
│   ├── test_queue.c
│   └── test_pool.c
├── examples/             # Exemples complets d'utilisation
│   ├── example_control_loop.c    # Boucle de régulation lockstep (Barrière + Sémaphore)
│   └── example_sensor_pipeline.c # Pipeline télémétrie multi-capteurs (Queue + Pool + RWLock)
├── bench/                # Bancs de mesure quantitatifs (latence et débit)
│   ├── bench_sync.c      # Micro-benchmarks de surcharge et contention
│   └── bench_queue.c     # Benchmark de débit MPMC (backpressure vs buffer large)
├── CMakeLists.txt        # Configuration CMake multiplateforme
├── Makefile              # Raccourcis de compilation (all, test, bench, doc, clean)
├── Doxyfile              # Configuration Doxygen pour la documentation HTML
└── README.md             # Ce document
```

---

## Prérequis et Outils

- **Compilateur C :** GCC ≥ 9.0 ou Clang ≥ 10.0 (standard **C11**).
- **Bibliothèque C :** glibc ≥ 2.30 sous Linux (`pthread_mutex_clocklock`). Testé avec glibc 2.39.
- **Threads :** POSIX Threads (`pthread`).
- **Générateur de build :** CMake ≥ 3.16 et Make (ou Ninja / MinGW Makefiles).
- **Documentation :** Doxygen (optionnel).

---

## Compilation et Exécution

### Utilisation du Makefile

Le projet intègre un `Makefile` racine encapsulant les commandes CMake :

```bash
# Compiler la bibliothèque statique, les tests, exemples et benchmarks
make

# Exécuter les 7 suites de tests unitaires via CTest
make test

# Compiler les exemples d'utilisation
make examples

# Compiler et lancer les bancs d'essai quantitatifs
make bench

# Générer la documentation Doxygen dans docs/html/
make doc

# Nettoyer les artefacts de compilation et la documentation générée
make clean
```

### Utilisation directe de CMake (Windows / Linux)

#### 1. Configuration et Construction
```bash
cmake -B build -S .
cmake --build build
```
*(Sur Windows avec MinGW, spécifiez le générateur si nécessaire : `cmake -B build -G "MinGW Makefiles"`)*

Les avertissements sont traités comme des erreurs pour la bibliothèque (`-Wall -Wextra -Werror`). Pour les désactiver : `-DRTSYNC_WERROR=OFF`.

#### 2. Exécution des Tests Unitaires
```bash
ctest --test-dir build --output-on-failure
```

Un seul test : `ctest --test-dir build -R test_mutex --output-on-failure`.

#### 3. Exécution des Exemples
```bash
# Exemple 1 : Boucle de contrôle synchrone cadencée
./build/example_control_loop       # ou .\build\example_control_loop.exe sur Windows

# Exemple 2 : Pipeline de traitement de capteurs
./build/example_sensor_pipeline    # ou .\build\example_sensor_pipeline.exe sur Windows
```

#### 4. Exécution des Benchmarks Quantitatifs
```bash
# Mesures de latence unitaire et contention (Mutex, Sem, RWLock, Barrier, Pool)
./build/bench_sync

# Mesures de débit MPMC sous charge
./build/bench_queue
```

---

## Validation

Les 7 suites de tests totalisent 4521 vérifications, toutes réussies sous **Windows (MinGW)** et sous **Linux (Ubuntu 24.04, WSL2)**. Sous Linux, la bibliothèque est compilée sans avertissement avec `-Wall -Wextra -Werror`.

| Outil (Linux) | Résultat sur les 7 suites |
| :--- | :--- |
| **ThreadSanitizer** | Aucune course de données (un avertissement attendu dans `test_mutex`, provoqué par le test volontaire de déverrouillage par un non-propriétaire). |
| **AddressSanitizer + UBSan** | Aucune erreur. |
| **Valgrind memcheck** | 0 erreur, 0 octet perdu à la sortie (aucune fuite). |
| **Valgrind helgrind** | Aucune course de données ni inversion d'ordre de verrouillage. |

> Ces outils couvrent les scénarios des tests, pas tous les entrelacements possibles. Sous Valgrind 3.22, 4 vérifications de `test_mutex` échouent : `pthread_mutex_clocklock` sur un mutex à héritage de priorité avec `CLOCK_MONOTONIC` renvoie `EINVAL`. Il s'agit d'une limite de Valgrind (reproduite avec un programme pthread seul, sans `librtsync`) ; le même test passe nativement.

Les deux exemples (`examples/`) s'exécutent correctement sous Windows et Linux, et la documentation Doxygen se génère sans aucun avertissement.

---

## Bancs d'Essai et Mesures Quantitatives

Les bancs de `bench/` mesurent la latence et le débit avec l'horloge monotone. **Les résultats dépendent fortement de la plateforme**, car l'héritage de priorité n'existe que sous Linux. Chaque tableau indique donc ses conditions. Toutes les valeurs sont indicatives (exécutions courtes, machine non dédiée).

### 1. Windows / MinGW (sans héritage de priorité)
Moyenne de deux exécutions.

| Mesure | Résultat |
| :--- | :--- |
| `rtsync_mutex`, 1 / 2 / 4 / 8 threads | ≈ 29 / 41 / 45 / 82 ns par opération |
| `rtsync_sem`, cycle P/V | ≈ 22 ns par opération |
| `rtsync_rwlock`, 4 threads : 100 % lecture / 90-10 / 50-50 | ≈ 17,1 / 5,1 / 3,8 Mop/s |
| `rtsync_barrier`, 2 / 4 / 8 threads | ≈ 12,5 / 23,2 / 43,9 µs par tour |
| `rtsync_pool`, 1 / 2 / 4 workers | ≈ 6,5 M / 3,6 M / 1,1 M tâches/s |

### 2. Linux (WSL2, mutex à héritage de priorité) : coût de la garantie temps réel
Sous Linux, chaque verrou en conflit passe par le noyau (futex PI). Le coût est négligeable sans contention (≈ 28 ns pour un thread) mais élevé dès que plusieurs threads se disputent le même verrou. Comparaison avec une copie de test de la bibliothèque dont l'héritage de priorité est désactivé :

| Mesure (4 threads sauf mention) | Avec héritage de priorité (Linux, comportement normal) | Sans héritage de priorité (expérience) |
| :--- | :---: | :---: |
| Mutex (ns par opération) | 17 133 | 106 |
| RWLock, 100 % lecture (Mop/s) | 0,03 | 8,26 |
| Barrière, 8 threads (µs par tour) | 303 | 124 |
| Pool, 2 workers (tâches/s) | 17 396 | 865 498 |
| File MPMC 4P/4C, 256 slots (msg/s) | 28 498 | 3 026 980 |

Un test avec des mutex pthread bruts confirme l'origine du ralentissement : à 4 threads, un mutex par défaut coûte ≈ 60 ns par opération, le même mutex avec `PTHREAD_PRIO_INHERIT` ≈ 17 000 ns, et la vérification d'erreurs seule (`ERRORCHECK`) ajoute environ 15 %. Ces mesures sont un pire cas : les bancs n'effectuent aucun travail dans la section critique.

### 3. Débit de la file MPMC (Windows / MinGW)
Transfert de 100 000 messages :

| Configuration | Capacité du Buffer | Débit (msg/s) | Latence moyenne |
| :---: | :---: | :---: | :---: |
| **1P / 1C** | 16 (forte contre-pression) | ≈ 1,9 M | ≈ 527 ns |
| **2P / 2C** | 16 | ≈ 1,65 M | ≈ 605 ns |
| **1P / 1C** | 256 | 5,5 à 6,8 M | 146 à 182 ns |
| **2P / 2C** | 256 | ≈ 4,1 M | ≈ 242 ns |
| **4P / 4C** | 256 | 2,9 à 3,1 M | 324 à 345 ns |

> Un buffer de 256 slots donne environ 3 fois le débit d'un buffer de 16 pour 1P/1C, car les producteurs et consommateurs s'arrêtent moins souvent sur un buffer plein ou vide.

---

## Choix Techniques et Conception Temps Réel

1. **Fabrique unique de primitives bas niveau :**  
   Aucun composant ne crée de `pthread_mutex_t` ou `pthread_cond_t` brut. Tous passent par `rtsync_pi_mutex_init()` (héritage de priorité + `ERRORCHECK`) et `rtsync_cond_init()` (variable de condition liée à `CLOCK_MONOTONIC`), pour appliquer la même politique partout.
2. **Horloge monotone :**  
   Sous Linux, les échéances absolues sont calculées sur `CLOCK_MONOTONIC`, insensible aux ajustements de date système et aux synchronisations NTP. Chaque échéance est calculée **une seule fois** avant la boucle d'attente, qui re-teste sa condition à chaque réveil (réveils intempestifs).
3. **Zéro allocation après `create()` :**  
   Toute la mémoire (tampon circulaire de la file, threads du pool, etc.) est allouée à la création. Aucun appel à `malloc()` ni `free()` pendant les boucles de traitement.
4. **Destruction sûre :**  
   `destroy()` renvoie `EBUSY` tant qu'un thread utilise encore l'objet, y compris un thread déjà libéré mais pas encore sorti de `wait()` (barrière).
5. **Couche de portabilité Linux / Windows :**  
   Conçu pour Linux, le code contient des solutions de repli sous Windows/MinGW (`winpthreads`) : voir [Limites Connues](#limites-connues).

---

## Limites Connues

- **Windows / MinGW :** `winpthreads` ne gère pas `PTHREAD_PRIO_INHERIT` (le mutex est créé **sans** héritage de priorité) ni l'horloge monotone des variables de condition (les échéances utilisent `CLOCK_REALTIME`). Les garanties temps réel ne sont donc effectives que sous Linux. Le code convertit aussi `EINVAL` en `EPERM` lors d'un déverrouillage par un non-propriétaire, pour respecter l'API.
- **Coût de l'héritage de priorité :** sous contention forte, les primitives à base de mutex sont nettement plus lentes avec `PTHREAD_PRIO_INHERIT` (voir les mesures ci-dessus). C'est le prix de la garantie contre l'inversion de priorité.
- **Mesures :** réalisées sous WSL2 (machine virtuelle) et Windows, en une ou deux exécutions. Elles sont à reproduire sur matériel Linux dédié, idéalement avec `PREEMPT_RT`, avant toute conclusion chiffrée définitive.
- **Validation :** les analyseurs ont été exécutés sur les scénarios des tests uniquement.

---

## Documentation Doxygen

La documentation complète de l'API est générée automatiquement à partir des commentaires structurés dans les en-têtes :

```bash
doxygen Doxyfile
```
Les fichiers HTML sont créés dans `docs/html/index.html` et peuvent être visualisés dans n'importe quel navigateur. Les fonctions, leurs paramètres et leurs codes d'erreur se trouvent dans l'onglet **Fichiers**.

---

## Auteurs

- **Équipe de développement :** Youssef El Afifi - Ayoub Boukakar - Ayoub Gourstane
- **Date :** Novembre 2026
