# GPSAM — mathematical and algorithmic specification

[Project README](../README.md) · [Documentation index](../README.md#documentation)

The **Generalized Plant Stress Assessment Model (GPSAM)** is a project-specific, parametric engineering heuristic, not an established scientific standard. It combines individual risk scores (0–100), exposure duration, historical trends, daily light exposure and environmental interactions. Priorities are determined automatically; users do not assign sensor weights. Scores estimate environmental risk, not measured physiological damage.

### Instantaneous risk

[`RiskEvaluator`](../TErraBuddy/src/RiskEvaluator.cpp) implements the first stage of GPSAM as a stateless, hardware-independent evaluator. It receives a `SensorReading` and species-specific `ParameterLimits`, and returns a `RiskAssessment` without maintaining history or accessing hardware.

For supported deviations outside the optimal interval, the model uses linear interpolation and extrapolation, capped at 100:

$$
R=\min\left(100,\frac{|x-O|}{|C-O|}\cdot80\right)
$$

Where $x$ is the measured value, $O$ is the corresponding optimal boundary, $C$ is the corresponding critical boundary, and $R$ is the risk score. Inside the optimal interval, the score is zero. At a critical boundary it is 80. The score is rounded to the nearest integer after saturation.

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

### Persistence and trends

GPSAM distinguishes transient deviations from persistent adverse conditions. Temporal persistence and historical trends remain separate from instantaneous risk scores.

[`HistoryManager`](../TErraBuddy/src/HistoryManager.cpp) maintains a circular buffer of up to 16 valid samples for each of temperature, soil moisture and light. Continuous exposure counters are independent of buffer capacity. [`TemporalEvaluator`](../TErraBuddy/src/TemporalEvaluator.cpp) compares exposure against species-specific tolerances. [`DailyLightTracker`](../TErraBuddy/src/HistoryManager.cpp), defined in [`HistoryManager.h`](../TErraBuddy/src/include/HistoryManager.h) and implemented in [`HistoryManager.cpp`](../TErraBuddy/src/HistoryManager.cpp), integrates light exposure across explicitly opened and closed days.

#### Mathematical model

Temporal persistence is dimensionless:

$$P=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Both durations are expressed in seconds. When $P<1$ the tolerance has not been reached; $P=1$ indicates it has been reached; $P>1$ indicates it has been exceeded. `attentionDue` is true when $P\geq1$. Unknown tolerances leave persistence unknown; the instantaneous score is not modified. The applicable tolerance is selected using actual threshold boundaries, not rounded scores.

The arithmetic mean, minimum and maximum describe the current historical window:

$$\bar{x}=\frac{1}{N}\sum_{i=1}^{N}x_i$$

Here $N$ is the number of stored valid measurements. The trend uses the oldest and newest samples:

$$T=\frac{x_{\mathrm{last}}-x_{\mathrm{first}}}{(t_{\mathrm{last}}-t_{\mathrm{first}})/3600}$$

With timestamps expressed in seconds, the units are °C/h, percentage points/h or lux/h. The implementation uses millisecond timestamps and a conversion factor of 3,600,000. Positive trends indicate increasing values, negative trends decreasing values; biological significance depends on the thresholds and deviation. A trend requires at least two samples.

#### Historical storage and integrity

| Parameter | Sampling period | Window with 16 samples |
| --- | --- | --- |
| Temperature | 30 s | 7.5 min |
| Light | 30 s | 7.5 min |
| Soil moisture | 300 s | 75 min |

These windows assume uninterrupted sampling at the sampling periods (15 intervals). Exposure is accumulated only when both endpoints violate the same threshold. Optimal deviations use strict comparisons and critical exposure includes equality. Duplicate or non-forward timestamps are rejected; unsigned timestamp subtraction handles counter rollover within the supported half-range. Invalid readings and excessive gaps reset historical continuity. Unknown thresholds do not contribute to exposure counters.

### Daily light exposure

[`UtcLightTracker`](../TErraBuddy/src/UtcLightTracker.cpp) integrates light using UTC milliseconds from `gettimeofday()` after SNTP configuration (`pool.ntp.org`, `time.nist.gov`). The sketch estimates the acquisition UTC timestamp by subtracting the reading age from current UTC. `millis()` remains the reference for acquisition, exposure, hysteresis and alert timing. UTC is used for dated records and daily boundaries; instantaneous evaluation can continue without WiFi. UTC availability is determined by the clock range (2024-01-01 through UINT32_MAX epoch seconds), not by a direct SNTP status check.

Daily exposure uses the trapezoidal rule:

$$E=\sum_{i=1}^{N}\frac{L_{i-1}+L_i}{2}\frac{t_i-t_{i-1}}{3600}$$

Here timestamps are in seconds; the implementation divides millisecond intervals by 3,600,000. For a midnight boundary $b$, linear interpolation estimates the boundary illuminance:

$$L_b=L_a+(L_c-L_a)\frac{b-t_a}{t_c-t_a}$$

The two subintervals are integrated separately. Both monotonic and UTC gaps must be within the configured maximum (45 s for light), with a difference no greater than 2 s. Duplicate samples are rejected; backward time or jumps across more than one day reset integration. A valid day requires exactly 86,400,000 ms of coverage and known ordered optimal limits. Only the immediately preceding valid UTC day is available to daily assessment; incomplete days break consecutive-day evidence. Completed checkpoints are not overwritten by an older or equal day. Partial integration is not restored.

Complete days are compared with the profile’s optimal daily limits. Consecutive deficient or excessive days are counted and converted to seconds for persistence assessment, without assigning a fabricated instantaneous score.

### Combined risks

[`CombinedRiskEvaluator`](../TErraBuddy/src/CombinedRiskEvaluator.cpp) extends GPSAM with a stateless, hardware- and species-independent interaction model. It consumes three `TemporalAssessment` objects (temperature, soil moisture and instantaneous light) and returns a `CombinedAssessment` containing adjusted risks and three interaction results.

| Interaction | Temperature | Other parameter |
| --- | --- | --- |
| `DEHYDRATION` | Above optimal | Soil moisture below optimal |
| `HEAT_LIGHT_STRESS` | Above optimal | Light above optimal |
| `ROOT_STRESS` | Below optimal | Soil moisture above optimal |

#### Mathematical model

A rule is active only if both individual instantaneous assessments are valid, their deviation directions match the rule and both original scores are at least 20. The bonus is:

$$\Delta R=\operatorname{round}\left(\min(20,0.25\cdot\min(R_A,R_B))\right)$$

Here $R_A$ and $R_B$ are the original instantaneous risk scores. The adjusted risk for parameter $i$ is:

$$R'_i=\min\left(100,R_i+\max(\{0\}\cup\{\Delta R_{i,j}:j\text{ active}\})\right)$$

Only the largest applicable bonus is used; bonuses do not accumulate. Without an active rule, the bonus is zero. For example, scores of 60 and 40 yield a bonus of 10 and adjusted scores of 70 and 50. Adjusted severity is classified using `RiskEvaluator::classify()`.

Adjusted assessments retain exposure, persistence and trend. Interactions are marked `ESTIMATED`; invalid risks cannot activate rules. Daily light assessments are not substitutes for instantaneous light inputs.

### Dynamic prioritisation

[`PriorityManager`](../TErraBuddy/src/PriorityManager.cpp) ranks environmental deviations from the individual, temporal and combined GPSAM assessments. It accepts a `CombinedAssessment` and an optional latest valid daily light `TemporalAssessment`, returning a `PriorityAssessment` with up to four entries ordered by decreasing priority. The module is stateless, hardware- and species-independent and uses fixed-size arrays and insertion sort without dynamic allocation.

#### Priority groups and ordering

| Priority group | Eligibility |
| --- | --- |
| Highest | Quantified deviations with adjusted scores of 20–100. |
| Intermediate | Unquantified deviations with a known tolerance that has been reached or exceeded. |
| Lowest | Quantified deviations with adjusted scores of 0–19. |

Within each group, conditions are compared lexicographically: higher adjusted score (when both are quantified), attention due, known temporal information, shorter remaining tolerance, shorter total tolerance, higher relative persistence, and an unfavourable trend. Remaining ties are resolved by soil moisture, temperature and light, then instantaneous before daily light for the same parameter. There are no user-defined weights or fixed sensor precedence except for tie-breaking.

#### Mathematical model

Remaining tolerance time, in seconds:

$$U_i=\max(0,t_{\mathrm{tolerance}}-t_{\mathrm{exposure}})$$

Lower values indicate higher urgency. The total tolerance duration is used as a provisional proxy for potential damage speed. Relative persistence is:

$$P_i=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Higher values indicate greater persistence. The comparator calculates ratios from the original durations using double precision. An instantaneous trend is unfavourable when a below-optimal measurement decreases or an above-optimal measurement increases.

The first entry is the dominant condition; its severity may be unknown. Conditions without a directional deviation are excluded. Persistent daily light deviations can qualify without a numerical score.

### Plant state and hysteresis

[`StateManager`](../TErraBuddy/src/StateManager.cpp) is a stateful, hardware-, species- and frontend-independent module that converts ranked GPSAM conditions into stable plant states. It receives a `PriorityAssessment`, a monotonic millisecond timestamp and caller-supplied coverage and nighttime flags. `StateAssessment` returns the consolidated state, pending candidate, transition-pending flag, change flag, coverage indicator and current state activation timestamp (`sinceMs`).

#### State mapping and stabilisation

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

### Alert management

[`AlertManager`](../TErraBuddy/src/AlertManager.cpp) tracks seven environmental conditions independently: cold, heat, dry soil, wet soil, instantaneous excess light, daily light deficiency and daily light excess. Unlike [`StateManager`](../TErraBuddy/src/StateManager.cpp), it does not restrict its evaluation to the dominant condition. It consumes a `CombinedAssessment`, a monotonic millisecond timestamp and an optional daily `TemporalAssessment`, returning an `AlertBatch` with up to seven events. It is stateful, hardware-independent and species-independent, and does not implement notification delivery.

#### Alert lifecycle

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

## Worked examples (illustrative, not botanical thresholds)

For an upper optimal limit of 25 °C, a critical limit of 35 °C and a measurement of 30 °C, the score is 40. At 35 °C it is 80. At 40 °C it saturates at 100. An exposure of 900 s with a 600 s tolerance gives persistence 1.5 and remaining tolerance 0 s. Two samples of 100 and 300 lux separated by 30 s contribute 1.667 lux·h. These examples demonstrate the equations, not actual species recommendations.

## Limitations

Coefficients, thresholds and tolerance durations require botanical validation. Air humidity is not scored. Daily deficiency has no fabricated numerical risk. Automatic night detection is pending. See [validation](VALIDATION.md).
