---
title: "Bang–bang control - Wikipedia"
source: "https://en.wikipedia.org/wiki/Bang%E2%80%93bang_control"
author:
  - "[[Contributors to Wikimedia projects]]"
published: 2006-07-15
created: 2026-04-06
description:
tags:
  - "clippings"
---
![](https://upload.wikimedia.org/wikipedia/commons/thumb/9/9c/Kochendwasserger%C3%A4t.JPG/250px-Kochendwasserger%C3%A4t.JPG)

A water heater that maintains desired temperature by turning the applied power on and off (as opposed to continuously varying electrical voltage or current ) based on temperature feedback is an example application of bang–bang control. Although the applied power switches from one discrete state to another, the water temperature will remain relatively constant due to the slow nature of temperature changes in materials. Hence, the regulated temperature is like a sliding mode of the variable structure system setup by the bang–bang controller.

![](https://upload.wikimedia.org/wikipedia/commons/thumb/5/5a/Zweipunkt.svg/250px-Zweipunkt.svg.png)

Symbol for a bang–bang control

In [control theory](https://en.wikipedia.org/wiki/Control_theory "Control theory"), a **bang–bang controller** (**hysteresis**, **2 step** or **on–off** controller), is a [feedback controller](https://en.wikipedia.org/wiki/Feedback_control "Feedback control") that switches abruptly between two states. These controllers may be realized in terms of any element that provides [hysteresis](https://en.wikipedia.org/wiki/Hysteresis "Hysteresis"). They are often used to control a plant that accepts a binary input, for example a furnace that is either completely on or completely off. Most common residential [thermostats](https://en.wikipedia.org/wiki/Thermostats "Thermostats") are bang–bang controllers. The [Heaviside step function](https://en.wikipedia.org/wiki/Heaviside_step_function "Heaviside step function") in its discrete form is an example of a **bang–bang control** signal. Due to the [discontinuous](https://en.wikipedia.org/wiki/Discontinuous "Discontinuous") control signal, systems that include bang–bang controllers are [variable structure systems](https://en.wikipedia.org/wiki/Variable_structure_systems "Variable structure systems"), and bang–bang controllers are thus variable structure controllers.

## Bang–bang solutions in optimal control

In [optimal control](https://en.wikipedia.org/wiki/Optimal_control "Optimal control") problems, it is sometimes the case that a control is restricted to be between a lower and an upper bound. If the optimal control switches from one extreme to the other (i.e., is strictly never in between the bounds), then that control is referred to as a bang–bang solution.

Bang–bang controls frequently arise in minimum-time problems. For example, if it is desired for a car starting at rest to arrive at a certain position ahead of the car in the shortest possible time, the solution is to apply maximum acceleration until the unique *switching point*, and then apply maximum braking to come to rest exactly at the desired position.

A familiar everyday example is bringing water to a [boil](https://en.wikipedia.org/wiki/Boiling "Boiling") in the shortest time, which is achieved by applying full heat, then turning it off when the water reaches a boil. A closed-loop household example is most thermostats, wherein the heating element or air conditioning compressor is either running or not, depending upon whether the measured temperature is above or below the setpoint.

Bang–bang solutions also arise when the [Hamiltonian](https://en.wikipedia.org/wiki/Hamiltonian_\(control_theory\) "Hamiltonian (control theory)") is linear in the control variable; application of [Pontryagin's minimum or maximum principle](https://en.wikipedia.org/wiki/Pontryagin%27s_maximum_principle "Pontryagin's maximum principle") will then lead to pushing the control to its upper or lower bound depending on the sign of the coefficient of *u* in the Hamiltonian.[^1]

In summary, bang–bang controls are actually *optimal* controls in some cases, although they are also often implemented because of simplicity or convenience.

## Practical implications of bang–bang control

Mathematically or within a computing context there may be no problems, but the physical realization of bang–bang control systems gives rise to several complications.

First, depending on the width of the hysteresis gap and inertia in the process, there will be an oscillating error signal around the desired set point value (e.g., temperature), often saw-tooth shaped. Room temperature may become uncomfortable just before the next switch 'ON' event. Alternatively, a narrow hysteresis gap will lead to frequent on/off switching, which is often undesirable (e.g. an electrically ignited gas heater).

Second, the onset of the step function may entail, for example, a high electrical current and/or sudden heating and expansion of metal vessels, ultimately leading to [metal fatigue](https://en.wikipedia.org/wiki/Metal_fatigue "Metal fatigue") or other wear-and-tear effects. Where possible, continuous control, such as in [PID control](https://en.wikipedia.org/wiki/PID_control "PID control"), will avoid problems caused by the brisk state transitions that are the consequence of bang–bang control.

[^1]: Kamien, Morton I.; Schwartz, Nancy L. (1991). ["Discontinuous and Bang-Bang Control"](https://books.google.com/books?id=liLCAgAAQBAJ&pg=PA202). *Dynamic Optimization: The Calculus of Variances and Optimal Control in Economics and Management* (Second ed.). Amsterdam: North-Holland. pp. 202–208. [ISBN](https://en.wikipedia.org/wiki/ISBN_\(identifier\) "ISBN (identifier)") [0-444-01609-0](https://en.wikipedia.org/wiki/Special:BookSources/0-444-01609-0 "Special:BookSources/0-444-01609-0"). [Archived](https://web.archive.org/web/20220125060029/https://www.google.com/books/edition/Dynamic_Optimization_Second_Edition/liLCAgAAQBAJ?hl=en&gbpv=1&pg=PA202) from the original on 2022-01-25. Retrieved 2022-01-25.