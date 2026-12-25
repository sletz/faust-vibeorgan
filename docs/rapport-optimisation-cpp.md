---
title: Optimiser le moteur C++ de VibeOrgan
subtitle: Ce que l'optimisation du portage Faust apporte à l'original
date: 25 décembre 2026
document-style: article-a4
language: fr
---

# Résumé

Oui, une partie des optimisations du portage Faust vaut pour l'original. Appliquées au C++ de VibeOrgan 0.7.5, elles retirent en moyenne **32 % du coût d'une église** et **16 % de celui d'un orgue entier**, sur Apple M5.

- **À faire en premier** : écarter les tampons des lignes à retard dans la mémoire. Trois lignes de code suffisent, le son est identique au bit près, et une église coûte 23 % de moins.
- **À faire ensuite** : écrire en NEON les opérations vectorielles, qui ne le sont que pour x86 (son identique, Mac ARM seulement), puis regrouper les gains des filtres (arrondis différents, un peu moins de bruit).
- **À laisser de côté** : les changements faits dans la boucle des tuyaux. Ils font gagner 12 % à Faust et moins de 2 % au C++.

Une fois les deux moteurs optimisés, le C++ reste le plus rapide : la meilleure version Faust demande **1,7 fois** ses cycles sur un orgue entier.

# Ce qui s'applique à l'original

Gains cumulés, moyenne des dix orgues, un seul fil d'exécution :

| Changement | Église | Orgue entier | Son |
| :--- | ---: | ---: | :--- |
| 1. Écart entre les tampons | −23 % | −12 % | identique au bit près |
| 2. Avec les opérations NEON | −28 % | −14 % | identique au bit près |
| 3. Avec les gains regroupés | −32 % | −16 % | arrondis différents |

Le gain du premier changement va de 16 à 26 % selon l'église, et de 7 à 17 % selon l'orgue.

## Écarter les tampons des lignes à retard

Chaque église fait tourner deux réseaux de 32 lignes à retard. Leurs tampons ont des tailles en puissances de 2, se suivent en mémoire et sont tous écrits au même index, `position_`. Les 32 écritures d'un échantillon tombent donc dans les mêmes ensembles du cache L1. Un ensemble n'a que 8 à 12 places : les lignes de cache se chassent l'une l'autre, et une grande partie des écritures doit retourner au cache L2.

Dans `reverb/FeedbackDelayNetwork.cpp`, il suffit de laisser 48 échantillons entre deux tampons :

```diff
+// Samples between two buffers. All are written at the same index of 2^n samples: side by side,
+// the 32 of a network fall in the same sets of the L1 cache and evict one another.
+constexpr std::size_t bufferGap = 48;

-        memory += mask_[line] + 1;
-        allpassMemory += allpassMask_[line] + 1;
+        memory += mask_[line] + 1 + bufferGap;
+        allpassMemory += allpassMask_[line] + 1 + bufferGap;
```

La valeur exacte compte peu. Un réseau seul demande 975 cycles par échantillon sans écart, et de 638 à 643 avec un écart de 16 à 128 échantillons.

**Sur x86, la cible principale de l'original**, le gain n'est pas mesuré : je n'avais pas de machine. Une simulation du cache L1, avec les adresses que calcule le code, prévoit le même effet :

| Cache L1 simulé | Sans écart | Avec écart |
| :--- | ---: | ---: |
| Apple M5 (128 Ko, 8 voies) | 68 | 6 |
| Intel, 12ᵉ à 14ᵉ génération (48 Ko, 12 voies) | 90 | 20 |
| Intel plus anciens, AMD Zen 1 à 4 (32 Ko, 8 voies) | 132 | 21 |

Ce sont des échecs de cache par échantillon, pour les deux réseaux. La simulation ignore le préchargement : elle montre que le conflit existe, pas combien de temps il coûte.

## Écrire les opérations vectorielles en NEON

`reverb/Float4.h` traite quatre lignes à la fois avec SSE sur x86, et retombe sur des boucles ordinaires ailleurs. Une branche NEON corrige cela sur Mac ARM. Ce point ne vient pas de Faust : je l'ai vu en lisant le code.

```diff
+#elif defined(__aarch64__)
+#include <arm_neon.h>
+namespace organ::reverb {
+struct Float4 {
+    float32x4_t v;
+    static Float4 load(const float *p) noexcept { return {vld1q_f32(p)}; }
+    static Float4 all(float x) noexcept { return {vdupq_n_f32(x)}; }
+    void store(float *p) const noexcept { vst1q_f32(p, v); }
+    friend Float4 operator+(Float4 a, Float4 b) noexcept { return {vaddq_f32(a.v, b.v)}; }
+    friend Float4 operator-(Float4 a, Float4 b) noexcept { return {vsubq_f32(a.v, b.v)}; }
+    friend Float4 operator*(Float4 a, Float4 b) noexcept { return {vmulq_f32(a.v, b.v)}; }
+};
+} // namespace organ::reverb
```

## Regrouper les gains des filtres

Chaque ligne traverse sept filtres en cascade, et chacun commence par multiplier le signal par son coefficient `b0`. On peut réunir ces sept gains en un seul, appliqué avant la cascade :

```diff
+        for (auto &c : design.sections) {
+            design.gain *= c.b0;
+            c.b1 /= c.b0;
+            c.b2 /= c.b0;
+        }
         gain_.v[line] = float(design.gain);

-                const auto y = Float4::load(s.b0.v + i) * v + Float4::load(s.z1.v + i);
+                const auto y = v + Float4::load(s.z1.v + i);
```

Le calcul est le même, mais les arrondis en simple précision changent : le son s'écarte de l'original de −78 dB pour une église et de −68 dB pour un orgue entier. Ce n'est pas une perte. Comparé à un réseau en double précision, le bruit d'arrondi baisse :

| Signal d'entrée | Original | Gains regroupés |
| :--- | ---: | ---: |
| Bruit | −79,4 dB | −79,7 dB |
| Sinus à 55 Hz | −57,4 dB | −64,0 dB |
| Sinus à 220 Hz | −67,8 dB | −72,5 dB |

# Ce qui ne s'applique pas

| Optimisation du portage Faust | Dans l'original |
| :--- | :--- |
| Réduire les produits dans la boucle du tuyau | moins de 2 % de gain, dans l'incertitude de mesure |
| Chercher le retard du jet par une branche | déjà fait, par une boucle `while` |
| Passe-tout autour d'une seule ligne à retard | déjà fait |
| Ordre des instructions (`-ss 1`) | propre au code généré par Faust |

# La meilleure version C++ contre la meilleure version Faust

Les deux moteurs tournent dans le même programme, avec les mêmes tuyaux tenus, les mêmes entrées d'église et les mêmes accords de 11 à 26 tuyaux. Cycles par échantillon, moyenne des dix orgues :

| | C++ d'origine | C++ optimisé | Faust avant | Faust optimisé | Rapport des optimisés |
| :--- | ---: | ---: | ---: | ---: | ---: |
| Tuyau à bouche grave | 159 | 161 | 289 | 254 | 1,6 |
| Tuyau à bouche aigu | 467 | 470 | 692 | 608 | 1,3 |
| Anche | 594 | 592 | 736 | 730 | 1,2 |
| Église | 3300 | 2229 | 4492 | 3726 | 1,7 |
| **Orgue entier** | **6344** | **5302** | **10646** | **8984** | **1,7** |

Un tuyau « aigu » est ici un tuyau que le moteur calcule à 4 fois la fréquence d'échantillonnage ou plus.

```chart bar "Orgue entier, versions optimisées (cycles par échantillon)" y-max=16000
orgue, C++, Faust
n° 1, 4854, 8356
n° 2, 6091, 9970
n° 3, 7158, 12314
n° 4, 5781, 9862
n° 5, 3935, 6859
n° 6, 5554, 9614
n° 7, 3432, 5369
n° 8, 4054, 6753
n° 9, 6509, 11043
n° 10, 5655, 9702
```

Chaque moteur a gagné 16 % : l'écart entre eux n'a donc pas changé. Il a deux origines.

- **L'église** : le C++ traite quatre lignes à la fois, alors que le code généré par Faust les traite une par une. Sur l'orgue romantique français, cela fait environ 12 000 instructions par échantillon contre 24 500.
- **Les tuyaux graves** : le nombre d'instructions est voisin (environ 930), mais Faust y met 1,6 fois plus de cycles. Je n'en ai pas trouvé la cause. Reprendre le `tanh` à branches de l'original n'y change rien.

# Vérifications et limites

- **Tests de l'original** : la version avec les trois changements passe ses 15 tests de régression.
- **Identité du son** : les échantillons des versions 1 et 2 ont été comparés un à un à ceux de l'original, sur l'orgue romantique français (église seule et orgue entier). Pour le premier changement, la comparaison a aussi été faite en x86-64, sous Rosetta.
- **Mesures** : cycles comptés par le système, sur Apple M5, avec Apple clang 21, `-O3` et un seul fil. Chaque valeur est parmi les plus basses de plusieurs dizaines de fenêtres courtes. La machine servait à d'autres tâches en même temps ; les cycles y sont peu sensibles, mais des écarts de 1 à 2 % ne veulent rien dire.
- **Non fait** : aucune mesure sur Intel ou AMD, aucun essai avec Visual C++, aucune écoute.
- **Plusieurs fils** : l'original peut répartir le travail. Le temps gagné dépend alors de la place de l'église dans cette répartition ; je ne l'ai pas mesuré.
