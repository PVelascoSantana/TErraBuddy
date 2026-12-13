# GPSAM — Generalized Plant Stress Assessment Model

[Project README](../README.md) · [Architecture](ARCHITECTURE.md) · [Botanical profiles](BOTANICAL_PROFILES.md) · [Experimental validation](VALIDATION.md) · [Documentation index](../README.md#documentation)

## 1. Introduction

GPSAM is a project-specific parametric engineering heuristic that converts environmental measurements into interpretable assessments of conditions surrounding a plant. It addresses a practical embedded-system problem: a raw reading alone does not establish whether intervention is warranted, how urgent it is, or whether another condition should take precedence.

The model combines species-specific limits, numerical severity, continuous exposure, historical trends and interactions. Its outputs support a consolidated state and independent alerts. GPSAM estimates **environmental risk**, not measured physiological damage, and is neither an established botanical standard nor a scientifically validated physiological stress model.

NOTE: some mathematical symbols are written in plain text for compatibility with Markdown renderers. Illustrative graphs are AI generated

## 2. Design principles

| Principle | Consequence |
|---|---|
| Species-specific parametrisation | The same algorithms consume different botanical profiles without changing their logic. |
| Risk normalisation | Supported deviations share an integer scale of 0–100; this is not a probability or a calibrated equivalence of biological damage. |
| Temporal awareness | Intensity, continuous duration and trend remain separate quantities. |
| Environmental interactions | Explicit rules adjust individual risks when specified adverse conditions coincide. |
| Dynamic prioritisation | Lexicographic ordering replaces manually assigned weights. |
| State stabilisation | Hysteresis and confirmation suppress unnecessary changes. |
| Independent alerts | Multiple conditions can require attention regardless of the displayed state. |
| Explicit uncertainty | Unknown measurements, thresholds and scores are distinguished from valid zero values. |

### 2.1. Botanical parameters and confidence

A profile supplies optimal and critical bounds, persistence tolerances and daily light limits. The [profile schema](BOTANICAL_PROFILES.md) defines the JSON representation and validation constraints. Confidence codes `A`, `M`, `B`, `ND` map respectively to `DOCUMENTED`, `ESTIMATED`, `ESTIMATED`, `UNKNOWN` in C++. Unknown numerical thresholds become `NAN`; unknown durations carry `known=false` and zero seconds. These labels describe provenance, not statistical confidence intervals.

For example, the supplied [Boston fern profile](../TErraBuddy/data/plants/boston_fern.json) marks its temperature bounds 12, 16, 24 and 32 °C as M, M, B and B respectively; its daily minimum of 32,400 lux·h and three-day deficiency tolerance are B estimates. The profile is provisional and its identification flag is false. These are configuration values rather than demonstrated physiological limits. The profile's listed references have not been independently audited here.

## 3. Model overview

```mermaid
flowchart TD
  S[Environmental measurements] --> R[Instantaneous risk]
  P[Botanical profile] --> R
  S --> H[Historical statistics and exposure]
  P --> H
  R --> T[Temporal assessment]
  H --> T
  P --> T
  S --> L[Daily light integration]
  P --> L
  L --> D[Daily temporal assessment]
  P --> D
  T --> C[Combined environmental risks]
  C --> Q[Dynamic prioritisation]
  D --> Q
  Q --> M[Consolidated plant state]
  F[Coverage and nighttime flags] --> M
  C --> A[Independent alert lifecycle]
  D --> A
```

Daily exposure is not an instantaneous interaction input. The state machine uses ranked conditions, whereas alerts evaluate all relevant conditions independently. History, daily integration, state and alert managers retain state; the numerical evaluators and priority comparator do not. See [architecture](ARCHITECTURE.md) for interfaces and ownership.

## 4. Mathematical notation

| Symbol | Meaning | Unit / domain |
|---|---|---|
| $x_i$ | Measurement of parameter i | °C, relative soil index %, or lux |
| O-,O+ | Lower and upper optimal boundaries | Same as measurement |
| C-,C+ | Lower and upper critical boundaries | Same as measurement |
| O,C | Boundaries on the relevant deviation side | Same as measurement |
| Ri | Individual instantaneous risk | Integer 0–100 when valid |
| $R'_i$ | Adjusted risk | Integer 0–100 when valid |
| (Delta)$R_{i,j}$ | Bonus for interaction j affecting parameter i | Integer 0–20 |
| $t_{\mathrm{exposure}}$ | Continuous exposure duration | Seconds, nonnegative |
| $t_{\mathrm{tolerance}}$ | Configured tolerance | Positive seconds when known |
| Pi | Relative persistence | Dimensionless, nonnegative when known |
| $U_i$ | Remaining tolerance | Seconds, nonnegative when known |
| T | Endpoint-based historical trend | Measurement units per hour |
| $L_i$ | Illuminance at sample i | Lux, nonnegative |
| E | Accumulated illuminance exposure | Lux·h |
| $N$ | Number of samples or integration intervals as specified locally | Nonnegative integer |
| $t_i$ | Sample time | Seconds in equations unless explicitly milliseconds |

Unknown quantities are not numerical zeros. Risk validity and persistence availability are represented independently. Monotonic millisecond timestamps govern durations; UTC governs daily boundaries.


## 5. Instantaneous risk assessment

[`RiskEvaluator`](../TErraBuddy/src/RiskEvaluator.cpp) implements the first stage of GPSAM as a stateless, hardware-independent evaluator. It receives a `SensorReading` and species-specific `ParameterLimits`, and returns a `RiskAssessment` without maintaining history or accessing hardware.

For supported deviations outside the optimal interval, the model uses linear interpolation and extrapolation, capped at 100:

$$
R=\min\left(100,\frac{|x-O|}{|C-O|}\cdot80\right)
$$

Where $x$ is the measured value, O is the corresponding optimal boundary, C is the corresponding critical boundary, and R is the risk score. Inside the optimal interval, the score is zero. At a critical boundary it is 80. The score is rounded to the nearest integer after saturation.

| Score | Risk level |
| --- | --- |
| 0–19 | `OPTIMAL` |
| 20–39 | `MILD` |
| 40–59 | `MODERATE` |
| 60–79 | `SEVERE` |
| 80–100 | `CRITICAL` |

- Temperature and soil moisture are evaluated in both deviation directions; instantaneous light is evaluated within or above its optimal interval. Air humidity and instantaneous light deficiency are excluded from numerical evaluation.
- Invalid or non-finite readings, missing optimal boundaries, or missing or inconsistent critical boundaries required for a deviation yield an invalid assessment with level `UNKNOWN`. A known deviation direction may still be retained. Critical boundaries are not required for an in-range reading.
- Confidence is `DOCUMENTED` only when both thresholds used for scoring (or both optimal boundaries for an in-range reading) are documented; otherwise a valid assessment is `ESTIMATED`.
- Consumers must check `valid` before interpreting `score`: an unknown assessment has a zero-initialised numerical field, not a meaningful zero-risk score. `OPTIMAL` as a severity category also includes small nonzero deviations.

### Piecewise interpretation

For known and coherent boundaries, with both deviation directions supported, the unrounded function is:

```math
R_{\mathrm{raw}}(x)=
\left\{
\begin{array}{ll}
\min\left(100,80\frac{O_{-}-x}{O_{-}-C_{-}}\right) & x\lt O_{-}\\
0 & O_{-}\leq x\leq O_{+}\\
\min\left(100,80\frac{x-O_{+}}{C_{+}-O_{+}}\right) & x\gt O_{+}
\end{array}
\right.
```

The stored score is the nearest integer (`roundf`, halfway cases upward for nonnegative scores). The relevant critical bound must be strictly outside the corresponding optimal bound, preventing a zero denominator. The two slopes can differ: equal physical deviations need not yield equal scores. A score of zero can also result from rounding a small positive raw score.

![Illustrative piecewise risk function](assets/gpsam/instantaneous-risk.svg)

*Figure 1 — Synthetic thresholds, not a species profile. The line shows the continuous function before rounding; shaded bands use half-integer boundaries corresponding to the rounded severity classes. The critical points are 80, and the outer regions saturate at 100.*

The piecewise linear form has a small computational cost, is monotonic on each deviation side and makes thresholds directly interpretable. These are engineering advantages, not scientific justification for the chosen slopes or severity boundaries.


## 6. Temporal assessment

GPSAM distinguishes transient deviations from persistent adverse conditions. Temporal persistence and historical trends remain separate from instantaneous risk scores.

[`HistoryManager`](../TErraBuddy/src/HistoryManager.cpp) maintains a circular buffer of up to 16 valid samples for each of temperature, soil moisture and light. Continuous exposure counters are independent of buffer capacity. [`TemporalEvaluator`](../TErraBuddy/src/TemporalEvaluator.cpp) compares exposure against species-specific tolerances.

### Relative persistence and historical statistics

Temporal persistence is dimensionless:

$$P=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Both durations are expressed in seconds. When P<1 the tolerance has not been reached; $P=1$ indicates it has been reached; P>1 indicates it has been exceeded. `attentionDue` is true when P>=1. Unknown tolerances leave persistence unknown; the instantaneous score is not modified. The applicable tolerance is selected using actual threshold boundaries, not rounded scores.

The arithmetic mean, minimum and maximum describe the current historical window:

$$\bar{x}=\frac{1}{N}\sum_{i=1}^{N}x_i$$

Here $N$ is the number of stored valid measurements. The trend uses the oldest and newest samples:

$$T=\frac{x_{\mathrm{last}}-x_{\mathrm{first}}}{(t_{\mathrm{last}}-t_{\mathrm{first}})/3600}$$

With timestamps expressed in seconds, the units are °C/h, percentage points/h or lux/h. The implementation uses millisecond timestamps and a conversion factor of 3,600,000. Positive trends indicate increasing values, negative trends decreasing values; biological significance depends on the thresholds and deviation. A trend requires at least two samples.

### Historical storage and integrity

| Parameter | Sampling period | Window with 16 samples |
| --- | --- | --- |
| Temperature | 30 s | 7.5 min |
| Light | 30 s | 7.5 min |
| Soil moisture | 300 s | 75 min |

These windows assume uninterrupted sampling at the sampling periods (15 intervals). Exposure is accumulated only when both endpoints violate the same threshold. Optimal deviations use strict comparisons and critical exposure includes equality. Duplicate or non-forward timestamps are rejected; unsigned timestamp subtraction handles counter rollover within the supported half-range. Invalid readings and excessive gaps reset historical continuity. Unknown thresholds do not contribute to exposure counters.

### Continuous exposure and recovery

Four counters track below-optimal, above-optimal, at-or-below-critical and at-or-above-critical exposure independently. A sample pair adds its elapsed time only when both endpoints are usable, the sampling gap is permitted, and both violate the same threshold. Otherwise that counter resets. No interpolation of threshold-crossing times is performed. Critical exposure selects its corresponding tolerance rather than using the rounded risk class. An invalid sample or excessive gap also clears the historical window; a duplicate or non-forward timestamp is rejected without updating it. Unsigned 32-bit subtraction accepts forward intervals shorter than half the counter range (including rollover). Exported exposure seconds are truncated and saturated to the unsigned 32-bit range.

![Exposure and persistence through an illustrative deviation](assets/gpsam/temporal-persistence.svg)

*Figure 2 — Synthetic 30-second samples, lower optimal limit 20 °C, tolerance 120 s. The first below-limit sample starts the episode with zero accumulated time; the next valid pairs add 30 s each. Attention becomes due at 120 s of exposure. Recovery resets exposure; persistence outside the deviation is unavailable rather than a meaningful zero ratio.*

Remaining tolerance, when known, is $U_i=\max(0,t_{\mathrm{tolerance}}-t_{\mathrm{exposure}})$. A zero stored remaining time is not evidence of exhaustion unless timing is known. See the priority comparator below. Trends are rates of environmental change, not forecasts or physiological deterioration rates; short initial windows can amplify them.


## 7. Daily light exposure

[`UtcLightTracker`](../TErraBuddy/src/UtcLightTracker.cpp) integrates light on UTC day boundaries using acquisition timestamps estimated from the current UTC time and sample age. Monotonic time remains the reference for elapsed durations. The historical experimental firmware used a clock availability range from 2024-01-01 through UINT32_MAX epoch seconds, rather than a direct synchronisation-status check. See [architecture](ARCHITECTURE.md) for clock acquisition.

Daily exposure uses the trapezoidal rule:

$$E=\sum_{i=1}^{N}\frac{L_{i-1}+L_i}{2}\frac{t_i-t_{i-1}}{3600}$$

Here timestamps are in seconds; the implementation divides millisecond intervals by 3,600,000. For a midnight boundary $b$, linear interpolation estimates the boundary illuminance:

$$L_b=L_a+(L_c-L_a)\frac{b-t_a}{t_c-t_a}$$

The two subintervals are integrated separately. Both monotonic and UTC gaps must be within the configured maximum (45 s for light), with a difference no greater than 2 s. Duplicate samples are rejected; backward time or jumps across more than one day reset integration. A valid day requires exactly 86,400,000 ms of coverage and known ordered optimal limits. Only the immediately preceding valid UTC day is available to daily assessment; incomplete days break consecutive-day evidence. Completed checkpoints are not overwritten by an older or equal day. Partial integration is not restored.

Complete days are compared with the profile’s optimal daily limits. Consecutive deficient or excessive days are counted and converted to seconds for persistence assessment, without assigning a fabricated instantaneous score.

The production firmware and the incremental daily-light tests use the same `UtcLightTracker` implementation. Daily integration remains independent of the historical measurement buffers.


### Integration across midnight

![Trapezoidal integration split at UTC midnight](assets/gpsam/trapezoidal-integration.svg)

*Figure 3 — Synthetic samples of 100 and 300 lux at −15 and +15 seconds relative to midnight. The interpolated boundary is 200 lux. The two areas contribute 0.625 and approximately 1.042 lux·h to their respective days, totalling approximately 1.667 lux·h. This 30-second interval meets the gap limit provided monotonic timing and reading validity also agree.*

Low instantaneous illumination is not itself a numerical deficiency risk: darkness can be normal within a daily cycle. Instantaneous excess light can be scored against its upper bounds, whereas daily deficiency and excess compare the accumulated exposure with daily optimal limits. Consecutive valid days below or above the optimal interval contribute to their respective persistence counters; an optimal day clears both, and gaps or invalid days break consecutiveness. The current daily evaluator retains an unknown numerical severity even when a daily direction and persistence are known.

Lux·h measures photometric exposure. It is not DLI (daily light integral expressed as photosynthetic photon dose); a universal conversion without spectral information is not justified. In the [experiment](VALIDATION.md#43-daily-light-integration), the one complete valid day was below the configured minimum, but had not reached the three-day tolerance.


## 8. Combined environmental risks

[`CombinedRiskEvaluator`](../TErraBuddy/src/CombinedRiskEvaluator.cpp) extends GPSAM with a stateless, hardware- and species-independent interaction model. It consumes three `TemporalAssessment` objects (temperature, soil moisture and instantaneous light) and returns a `CombinedAssessment` containing adjusted risks and three interaction results.

| Interaction | Temperature | Other parameter |
| --- | --- | --- |
| `DEHYDRATION` | Above optimal | Soil moisture below optimal |
| `HEAT_LIGHT_STRESS` | Above optimal | Light above optimal |
| `ROOT_STRESS` | Below optimal | Soil moisture above optimal |

### Mathematical model

A rule is active only if both individual instantaneous assessments are valid, their deviation directions match the rule and both original scores are at least 20. The bonus is:

$$\Delta R=\mathrm{round}\left(\min(20,0.25\cdot\min(R_A,R_B))\right)$$

Here $R_A$ and $R_B$ are the original instantaneous risk scores. The adjusted risk for parameter $i$ is:

$$R'_i=\min\left(100,R_i+\max(\{0\}\cup\{\Delta R_{i,j}:j\text{ active}\})\right)$$

Only the largest applicable bonus is used; bonuses do not accumulate. Without an active rule, the bonus is zero. For example, scores of 60 and 40 yield a bonus of 10 and adjusted scores of 70 and 50. Adjusted severity is classified using `RiskEvaluator::classify()`.

Adjusted assessments retain exposure, persistence and trend. Interactions are marked `ESTIMATED`; invalid risks cannot activate rules. Daily light assessments are not substitutes for instantaneous light inputs.

The rules represent plausible co-occurring environmental challenges: heat with dry soil, heat with excess illumination, and cold with wet soil. They are engineering hypotheses about adverse combinations, not quantified botanical causal laws. The supplied profile references do not establish the interaction coefficients. Bonuses are calculated from original scores, so evaluation order cannot create a cascading increase. The caller must supply fresh assessments; the evaluator does not check timestamps itself.


## 9. Dynamic prioritisation

[`PriorityManager`](../TErraBuddy/src/PriorityManager.cpp) ranks environmental deviations from the individual, temporal and combined GPSAM assessments. It accepts a `CombinedAssessment` and an optional latest valid daily light `TemporalAssessment`, returning a `PriorityAssessment` with up to four entries ordered by decreasing priority. The module is stateless, hardware- and species-independent and uses fixed-size arrays and insertion sort without dynamic allocation.

### Priority groups and ordering

| Priority group | Eligibility |
| --- | --- |
| Highest | Quantified deviations with adjusted scores of 20–100. |
| Intermediate | Unquantified deviations with a known tolerance that has been reached or exceeded. |
| Lowest | Quantified deviations with adjusted scores of 0–19. |

Within each group, conditions are compared lexicographically: higher adjusted score (when both are quantified), attention due, known temporal information, shorter remaining tolerance, shorter total tolerance, higher relative persistence, and an unfavourable trend. Remaining ties are resolved by soil moisture, temperature and light, then instantaneous before daily light for the same parameter. There are no user-defined weights or fixed sensor precedence except for tie-breaking.

### Mathematical model

Remaining tolerance time, in seconds:

$$U_i=\max(0,t_{\mathrm{tolerance}}-t_{\mathrm{exposure}})$$

Lower values indicate higher urgency. The total tolerance duration is used as a provisional proxy for potential damage speed. Relative persistence is:

$$P_i=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Higher values indicate greater persistence. The comparator calculates ratios from the original durations using double precision. An instantaneous trend is unfavourable when a below-optimal measurement decreases or an above-optimal measurement increases.

The first entry is the dominant condition; its severity may be unknown. Conditions without a directional deviation are excluded. Persistent daily light deviations can qualify without a numerical score.

### Comparator hierarchy

```mermaid
flowchart TD
  A[Priority group] --> B[Adjusted score if both quantified]
  B --> C[Attention due]
  C --> D[Timing known]
  D --> E[Shorter remaining tolerance]
  E --> F[Shorter total tolerance]
  F --> G[Higher persistence ratio]
  G --> H[Unfavourable trend]
  H --> I[Soil then temperature then light]
  I --> J[Instantaneous before daily]
```

Each next criterion is consulted only when the previous criterion ties or is inapplicable; the three duration comparisons are skipped unless both entries have known timing. The trend criterion is a Boolean, not a comparison of absolute slopes. Unknown severity enters only if a known tolerance is exhausted. For example, two quantified deviations with score 50, tolerances 600 s and exposures 450 s and 300 s have remaining times 150 s and 300 s; neither is overdue, so the first ranks higher. This is not a weighted sum. A shorter total tolerance is only a proxy for potential damage speed.


## 10. Plant state and hysteresis

[`StateManager`](../TErraBuddy/src/StateManager.cpp) is a stateful, hardware-, species- and frontend-independent module that converts ranked GPSAM conditions into stable plant states. It receives a `PriorityAssessment`, a monotonic millisecond timestamp and caller-supplied coverage and nighttime flags. `StateAssessment` returns the consolidated state, pending candidate, transition-pending flag, change flag, coverage indicator and current state activation timestamp (`sinceMs`).

### State mapping and stabilisation

| Condition | State |
| --- | --- |
| Low / high temperature | `COLD` / `HOT` |
| Dry / excessively wet soil | `THIRSTY` / `OVERWATERED` |
| Daily light deficiency / excess light | `LOW_LIGHT` / `EXCESS_LIGHT` |
| No eligible adverse condition, adequate coverage | `HAPPY` or `SLEEPING` at night |
| No eligible adverse condition, inadequate coverage | `UNKNOWN` |

| Parameter | Value |
| --- | --- |
| Entry threshold | 20 (inclusive) |
| Retention threshold | 10 (exclusive) |
| Minimum switching margin | 10 |
| Transition confirmation | 60,000 ms |
| Critical threshold | 80 (inclusive) |

An adverse condition qualifies for entry when its valid adjusted score is at least 20 or `attentionDue` is true. An incumbent condition remains eligible while its valid score exceeds 10 or its temporal tolerance remains reached. The highest-ranked eligible candidate is selected; an eligible incumbent may prevent a switch. When both competing risks are quantified and the critical override does not apply, switching requires:

$$R'_{\mathrm{candidate}}-R'_{\mathrm{current}}\geq10$$

Unquantified overdue conditions use the existing priority ordering without a fabricated score or numerical switching margin. Normally the selected target state must remain selected for:

$$t_{\mathrm{now}}-t_{\mathrm{pending}}\geq60000\ \mathrm{ms}$$

A different target restarts confirmation; selection of the current state cancels it. A transition to `UNKNOWN` is immediate, as is a selected critical candidate when no critical eligible incumbent exists. Unsigned timestamp subtraction accommodates millisecond counter rollover. Confirmation tracks the target state, not the identity of a particular risk entry. Recovery and ordinary day/night transitions also require confirmation.

Inadequate coverage does not automatically override an eligible adverse condition. Nighttime only selects the default healthy state; it does not suppress adverse conditions. The caller must supply fresh assessments and reliable flags. `reset()` restores the initial unknown state.

### Automatic nighttime detection

[`NightDetector`](../TErraBuddy/src/NightDetector.cpp) derives the nighttime flag from local time and sustained low illumination, using a valid clock and fresh light measurements. Entry and exit use separate illumination thresholds and confirmation durations to avoid oscillation. The detector uses the configured local timezone; daily light integration continues to use UTC boundaries.

Invalid clock or light data and excessive sampling gaps interrupt nighttime evidence. The detector does not modify numerical risk scores, suspend sensor acquisition, or suppress independent alerts. The state machine still applies its own coverage requirements, risk priorities and transition rules before selecting `SLEEPING`.

### Candidate versus consolidated state

The dominant condition is the first ranked entry. The candidate is the first entry eligible for state entry, so it need not be the dominant entry. The incumbent is the first eligible entry mapping to the consolidated state. A pending state is a target awaiting confirmation, not necessarily the currently displayed state. If no candidate or retained incumbent is selected, the default depends on coverage and nighttime flags. `SLEEPING` is selected through the nighttime flag supplied by the integrated firmware.

![Illustrative state hysteresis and confirmation](assets/gpsam/state-hysteresis.svg)

*Figure 4 — Synthetic 10-second updates for a single high-temperature deviation, with adequate coverage, no overdue tolerance and initial HAPPY state. Early excursions above 20 do not persist for 60 s. A sustained candidate from 50 s becomes HOT at 110 s; fluctuations below 20 do not remove it while the score exceeds 10. Recovery begins at 180 s and is confirmed at 240 s.*

`HAPPY` indicates adequate coverage and no selected eligible adverse state; it is not a direct measurement of plant health. In the integrated backend, adequate coverage includes quantified temperature and soil risk, usable light with a quantified or below-optimal assessment, and an available previous valid daily assessment. An adverse candidate can still be selected without that coverage.


## 11. Independent alert management

[`AlertManager`](../TErraBuddy/src/AlertManager.cpp) tracks seven environmental conditions independently: cold, heat, dry soil, wet soil, instantaneous excess light, daily light deficiency and daily light excess. Unlike [`StateManager`](../TErraBuddy/src/StateManager.cpp), it does not restrict its evaluation to the dominant condition. It consumes a `CombinedAssessment`, a monotonic millisecond timestamp and an optional daily `TemporalAssessment`, returning an `AlertBatch` with up to seven events. It is stateful, hardware-independent and species-independent, and does not implement notification delivery.

### Alert lifecycle

| Event | Meaning |
| --- | --- |
| `OPENED` | A new condition meets the activation criteria. |
| `ESCALATED` | A known severity band of at least 2 exceeds the highest previously reported band. |
| `REMINDER` | An unresolved condition qualifies for a repeated notice. |
| `RESOLVED` | Recovery has been confirmed. |

An alert opens for a matching deviation when either the adjusted risk is known and critical, or a known positive temporal tolerance has been reached:

$$R'_i\geq80\quad\text{or}\quad P_i\geq1$$

Temporal activation additionally requires `persistenceKnown`, `attentionDue`, and a non-unknown tolerance confidence. Unknown severity is not assigned a fabricated score: `scoreKnown` distinguishes an unavailable score from a genuine zero. `dataKnown` indicates that the expected parameter and deviation direction are available, not necessarily that severity is quantified.

Severity bands are 1 (0–19), 2 (20–39), 3 (40–59), 4 (60–79) and 5 (80–100); band 0 denotes unknown severity. Escalation takes precedence over reminders and the highest notified band is retained until resolution. A reminder is eligible when an active, non-recovering condition has a known score or overdue tolerance and:

$$t_{\mathrm{now}}-t_{\mathrm{lastNotice}}\geq21600000\ \mathrm{ms}$$

Every emitted event updates the notice timestamp. The six-hour interval is measured from event generation, not successful delivery.

Recovery becomes eligible when the known deviation no longer matches the alert direction, or its known adjusted score is at most 10 and its tolerance is not overdue. Recovery must remain eligible across updates for:

$$t_{\mathrm{now}}-t_{\mathrm{recovery}}\geq60000\ \mathrm{ms}$$

Missing or unknown deviation data cancels recovery confirmation without closing the alert or generating a reminder. Matching unquantified, non-overdue deviations cannot confirm recovery, escalation or reminders. Unsigned timestamp subtraction supports millisecond counter rollover. The caller must supply fresh assessments, mark missing instantaneous deviations as `UNKNOWN`, and pass `nullptr` for missing or stale daily data.

### Lifecycle diagram

```mermaid
flowchart TD
  I[Inactive] -->|Matching deviation and critical or overdue| O[OPENED]
  O --> A[Active]
  A -->|Higher eligible severity band| E[ESCALATED]
  E --> A
  A -->|Eligible notice after six hours| N[REMINDER]
  N --> A
  A -->|Recovery eligible| R[Recovery pending]
  R -->|Recovery maintained for 60 seconds| X[RESOLVED]
  X --> I
  R -->|Recovery interrupted or data unknown| A
  A -->|Data unknown or no eligible event| A
```

The seven conditions are `COLD`, `HOT`, `DRY_SOIL`, `WET_SOIL`, `EXCESS_LIGHT`, `DAILY_LOW_LIGHT` and `DAILY_EXCESS_LIGHT`. The fixed-size batch can hold at most one event per condition per update. A missing score alone does not imply missing directional evidence. An active condition can remain unresolved even when no new notice is eligible. The checkpoint stores active conditions and highest notified bands; restoration restarts timing rather than assuming environmental continuity during downtime. Event generation is distinct from notification delivery; active alerts are exposed through the monitoring interface independently of the consolidated plant state.


### Monitoring context changes

Runtime species selection and custom profile activation use the same GPSAM algorithms with a different set of botanical parameters. When a new monitoring context is activated, incompatible historical measurements, exposure counters, daily integration, state transitions, alert lifecycles and nighttime detection are reset. Evaluation requires fresh measurements belonging to the new context.

Incompatible persistent checkpoints are invalidated, and temporary monitoring contexts do not overwrite the default profile's checkpoint. Renaming a plant does not change its botanical thresholds or reset GPSAM history. See [architecture](ARCHITECTURE.md#monitoring-contexts-and-persistence) for context identity and persistence behaviour.

## 12. Worked example

The following synthetic case is not a botanical recommendation or experimental result. Assume a generic profile with all listed bounds known, sufficient coverage, daytime, no active daily deviation, no previous alerts and an initial `HAPPY` state. The values illustrate the existing rules only.

| Parameter | Critical min | Optimal min | Optimal max | Critical max | Reading |
|---|---:|---:|---:|---:|---:|
| Temperature (°C) | 10 | 16 | 25 | 35 | 32.5 |
| Soil index (%) | 20 | 40 | 70 | 90 | 30 |
| Illuminance (lux) | Unknown | 100 | 1000 | 3000 | 500 |

Individual risks are $R_t=80(32.5-25)/(35-25)=60$, $R_s=80(40-30)/(40-20)=40$, and $R_l=0$. Temperature is above optimal and soil is below optimal. Assume continuous exposure and endpoint trends as follows:

| Parameter | Exposure (s) | Tolerance (s) | Persistence | Remaining (s) | Trend |
|---|---:|---:|---:|---:|---|
| Temperature | 300 | 600 | 0.5 | 300 | +8 °C/h |
| Soil | 900 | 900 | 1 | 0 | −8 percentage points/h |
| Light | — | — | Unknown | — | Not required |

Illustrative endpoint pairs of 31.5 to 32.5 °C over 450 s and soil index 40 to 30 over 4500 s yield the stated trends. The soil exposure is only the latest continuous 900 s, not the entire historical window; the older portion of the window may contain in-range samples. Both trends are unfavourable. The soil tolerance has been reached; temperature has not.

`DEHYDRATION` activates because both scores exceed 20 and directions match. The bonus is $\min(20,0.25\times40)=10$. The adjusted scores are 70 and 50; no other interaction applies. Temperature ranks first because adjusted severity precedes urgency within the same group, even though soil is overdue. The candidate state is `HOT`; if it remains selected for 60 s, it becomes the consolidated state. Neither adjusted score is critical, so no immediate critical transition applies.

Independently, `DRY_SOIL` generates an `OPENED` event because its tolerance is reached. `HOT` does not generate an alert at this point because its score is below 80 and its tolerance is not exhausted. Thus the displayed dominant state and the condition requiring an alert can differ. This example also illustrates why a consolidated state cannot replace the complete alert lifecycle.

For additional equation checks: 30 °C with upper optimal 25 °C and upper critical 35 °C scores 40; 35 °C scores 80; 40 °C saturates at 100. Exposure of 900 s against 600 s yields persistence 1.5 and remaining tolerance zero. A valid 30-second interval between 100 and 300 lux contributes approximately 1.667 lux·h.

## 13. Experimental verification

The [validation report](VALIDATION.md) documents a 50.09-hour hardware experiment and separate targeted checks. Its results are reported from the earlier analysis, not a fresh audit of raw logs.

| Behaviour | Evidence and scope |
|---|---|
| Instantaneous scoring | [Risk reconstruction](VALIDATION.md#42-mathematical-risk-evaluation): no mismatches for quantifiable observed risks; maximum temperature score 2, soil score 0. |
| Persistence | [Cold episode](VALIDATION.md#42-mathematical-risk-evaluation): 270 s of exposure against 7,200 s tolerance, ratio 0.0375, followed by reset. |
| Trends | [Trend analysis](VALIDATION.md#42-mathematical-risk-evaluation): soil reconstruction agrees within rounding; lower logging frequency limits exact temperature and light reconstruction. |
| Daily integration | [Daily exposure](VALIDATION.md#43-daily-light-integration): 534.448 lux·h recorded versus approximately 534.164 reconstructed (0.053% relative difference); only one complete valid day. |
| State and confirmation | [State evolution](VALIDATION.md#44-state-transitions-and-alerts): UNKNOWN to HAPPY after daily coverage became adequate, with approximately 60.15 s confirmation. Other hysteresis paths require targeted tests. |
| Alerts and recovery | [Post-experiment checks](VALIDATION.md#5-persistence-and-recovery): deliberately disconnected probe produced critical soil risk and alert; checkpoints and active alerts were restored. No alert occurred during continuous monitoring. |
| Combined risks and other edge cases | No interactions activated during the continuous trial. Deterministic tests address cases not naturally observed; see [test evidence](VALIDATION.md#6-unit-and-integration-testing). |

The experiment supports functional stability and mathematical consistency under the observed conditions. It does not establish biological validity or verify every algorithmic path. The current supplied Boston fern profile agrees with the reported temperature bounds, soil bounds, cold tolerance and daily minimum/tolerance; the exact experimental firmware and profile revision remain unconfirmed.

## 14. Design decisions and limitations

The following are technical trade-offs of the implemented design, not claims about undocumented historical motivations.

| Decision | Engineering advantage | Limitation |
|---|---|---|
| Piecewise linear scoring | Simple, monotonic and interpretable | Physiological responses need not be linear. |
| Common 0–100 scale | Comparable numerical severity for ordering | Does not establish biological equivalence across parameters. |
| Saturation at 100 | Bounded arithmetic and outputs | Extreme deviations beyond saturation cannot be distinguished by score. |
| Fixed 16-sample buffers | Predictable memory and bounded work | Limited history; gaps reset the window. |
| Endpoint trend | Low computation and direct units | Sensitive to endpoints and short windows; not a prediction. |
| Separate persistence | Distinguishes intensity and duration | Tolerances are provisional; continuity is sampled rather than measured continuously. |
| UTC daily integration | Avoids scoring normal darkness as deficiency | Requires complete coverage; lux·h is not DLI. |
| Limited maximum interaction bonus | Bounded, avoids cumulative amplification | Only three rules; coefficients lack physiological calibration. |
| Lexicographic priorities | Deterministic, no user weights | Earlier criteria dominate later ones; fallback order is an engineering choice. |
| Hysteresis and confirmation | Reduces state oscillation | Thresholds and timing may delay ordinary transitions. |
| Independent alert lifecycle | Multiple simultaneous conditions and controlled repeat events | Depends on fresh inputs and configured recovery and reminder policies. |
| Automatic nighttime detection | Stable presentation of nighttime conditions | Depends on clock and illuminance evidence; it is not a physiological model. |
| Context isolation | Prevents incompatible accumulated evidence from influencing a new profile | Changing context discards prior monitoring history and requires new evidence. |

Botanical thresholds, confidence codes, tolerance durations, severity boundaries, interaction coefficients and timing rules require broader validation. The analogue soil index is not volumetric water content and cannot reliably distinguish physical disconnection. Air humidity is monitored but not scored. Sensor flags do not independently establish measurement accuracy. Automatic nighttime detection depends on clock availability, local timezone configuration and measured illumination; it does not establish a plant's physiological sleep state. Unknown evidence is intentionally preserved rather than replaced by numerical estimates.

GPSAM is an embedded environmental decision model. Its mathematical consistency and software behaviour can be tested independently of whether it predicts physiological plant stress; that latter question requires separate biological evidence.