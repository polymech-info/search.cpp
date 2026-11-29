# Beyond the Application: Human–Machine Interaction in a Personal AI Mesh

**Tanit research & product strategy · 29 November 2026**  
**Status:** Exploratory research brief; not an implementation specification or safety assessment.

## Executive summary

Tanit is moving from a collection of desktop and mobile utilities towards a personal computing environment in which paired nodes provide access to content, conversation, sensors and potentially physical equipment. A person may retrieve a recording stored on a phone from a desktop, listen to an office document in a car, consult a machine manual in a workshop, or ask about equipment connected through Modbus.

The hypothesis is that the primary unit of interaction becomes the person's task rather than the application or device. This is not an entirely new idea: ubiquitous computing, distributed cognition, personal information management, mixed-initiative interfaces and industrial human factors anticipated much of it. What is changing is the practical availability of flexible language interfaces, personal retrieval, and inexpensive networked controllers within the same environment.

The opportunity is not an assistant that can do everything. It is an assistant that can find the right evidence, choose the right interaction surface, understand which device owns an artifact, and distinguish observation from authorized action. Human authority and reliable local control must survive the loss of connectivity, model mistakes and ambiguous instructions.

Three priorities follow:

1. Make distributed personal information reliably discoverable and usable, including its provenance, date, access permissions and absence when devices are unavailable.
2. Make conversation continuous across devices, but preserve privacy boundaries, uncertainty and the user's ability to correct the system.
3. Make physical equipment understandable through typed, read-only capabilities first. Add consequential actions only through independently engineered controls and explicit authority boundaries.

This brief separates published research, reported product developments and proposed Tanit research hypotheses. The latter are not claims of proven usability, safety or market novelty.

## 1. From operating applications to interacting with an environment

The traditional interaction model asks users to locate a device, select an application, navigate its information architecture and perform an operation. The same task may involve several unrelated interfaces. A connected voice agent can reduce those transitions, but it must still know where evidence comes from and what operations are actually possible.

| Conventional interaction | Personal mesh interaction | New problem |
|---|---|---|
| Open a file manager and locate a recording | Ask for a recording by subject and date | Coverage, provenance, duplicate artifacts |
| Open a document on a particular computer | Request the document from a different node | Authorization, offline access, continuity |
| Check a controller's HMI | Ask for machine condition and recent changes | Freshness, units, valid interpretation |
| Follow a maintenance checklist | Retrieve the applicable procedure and supporting history | Wrong model/revision, untrusted instructions |
| Execute an application command | Express an intention and inspect a proposed action | Ambiguity, consent, confirmation, accountability |

The mesh should therefore be understood as a distributed interaction environment, not a single omniscient computer. Each device retains its own availability, authority, resources and local responsibilities. A conversational layer can unify the user's experience without pretending that those distinctions have vanished.

A useful working term is **personal cognitive infrastructure**: a user-governed collection of information resources, interaction surfaces and bounded capabilities that supports remembering, understanding and acting. This is a proposed framing for Tanit, not an established scientific category.

## 2. Foundations and related work

### 2.1 Ubiquitous computing and calm technology

Mark Weiser's *The Computer for the 21st Century* (1991) describes computation distributed throughout ordinary surroundings [1]. His later work with John Seely Brown on calm technology emphasizes managing attention rather than constantly demanding it [2]. Bell and Dourish's 2007 critique of ubiquitous computing challenges overly tidy visions of a seamless technological future [3]. Dey's context-aware computing work provides an engineering foundation for using contextual information [4].

**Implications for Tanit:** a phone, desktop, workshop HMI and voice endpoint should cooperate around the user's activity. Voice is one interaction surface, not a replacement for screens, buttons and manual control. Most routine operations should remain quiet. A system must cope with the messy realities of intermittent networks, shared rooms, legacy equipment and conflicting user preferences.

**Research gap:** how can an assistant adapt to the current task without making invasive or incorrect assumptions about the user's attention, location or intentions? Context should be evidence with a timestamp and scope, not unquestionable truth.

### 2.2 Distributed cognition and the extended mind

Hollan, Hutchins and Kirsh (2000) propose distributed cognition as a basis for HCI: analyze cognitive activity across people, artifacts and representations rather than treating the individual interface as the whole system [5]. Clark and Chalmers' *The Extended Mind* (1998) argues philosophically for the cognitive role of suitably integrated external resources [6]. Risko and Gilbert's review of cognitive offloading examines why people delegate cognitive effort to external aids and what consequences follow [7]. Hollnagel and Woods' *Joint Cognitive Systems* applies a related system-level perspective to human work with complex technology [8].

**Implications for Tanit:** a recorded conversation, a transcript, a maintenance history and a live controller reading can collectively support a person's reasoning. This does not establish that an LLM thinks like a person. Instead, it shifts evaluation towards whether the human-plus-system performs better than the human using conventional tools.

**Research gap:** does convenient recall improve long-term knowledge, or does it create dependence on retrieval? Does the agent help the user understand equipment or merely provide answers that are difficult to verify? Measure unaided performance and recovery when the assistant is unavailable, not just task speed with it present.

### 2.3 Personal information management and lifetime archives

William Jones' *Keeping Found Things Found* examines how people manage and retrieve their own information [9]. Microsoft's MyLifeBits research, begun in 2001, explored lifetime storage of heterogeneous personal material [10]. Ink & Switch's local-first software essay (2019) emphasizes offline operation, ownership, cross-device collaboration and long-term access [11].

**Implications for Tanit:** recording, transcription and search form a loop. Captured material becomes retrievable by meaning and context, rather than relying exclusively on folders. Federated search can leave authoritative copies on their owning nodes. It is not equivalent to a fully offline, replicated local-first system: a disconnected owner can still make content unavailable.

**Research gap:** when users ask for a past event, what counts as a satisfactory answer? A title, an excerpt, the original recording, or a time-aligned citation may each be appropriate. Search success is not merely relevance; it includes the ability to reopen and verify the evidence.

### 2.4 Mixed initiative, situated action and human agency

Horvitz's 1999 work on mixed-initiative interfaces studies the balance between direct manipulation and automated assistance under uncertainty [12]. Suchman's *Human-Machine Reconfigurations* (2007) cautions against treating formal plans as complete accounts of how people act in real situations [13]. Amershi et al.'s 2019 human–AI interaction guidelines address expectations, correction and the evolution of assistance [14]. Norman's *The Design of Everyday Things* provides a foundation in feedback, discoverability and constraints [15].

**Implications for Tanit:** a person saying “get the machine ready” has not necessarily supplied a complete operational instruction. The system should distinguish what was said, what it inferred, what evidence supports the inference, and which operations are actually authorized. Users should be able to inspect, correct and cancel a proposed action through either voice or the UI.

**Research gap:** determine when a question is cheaper than a mistake. Asking for confirmation of every low-risk operation destroys usefulness; guessing about consequential actions creates unacceptable risk. The right initiative depends on ambiguity, interruption cost and consequence, not simply model confidence.

### 2.5 Industrial automation, human factors and safety

Bainbridge's *Ironies of Automation* (1983) describes how automation can leave operators with harder tasks while reducing the practice required to handle failures [16]. Parasuraman, Sheridan and Wickens (2000) distinguish automation across stages of acquisition, analysis, decision and action [17]. Leveson's *Engineering a Safer World* treats safety as a property of a sociotechnical control system [18]. NIST SP 800-82 Rev. 3 provides operational technology security guidance with attention to reliability and safety; Rev. 4 was available as an initial public draft at the time of this review [19].

**Implications for Tanit:** natural language can be a useful supervisory interface, but must not become a real-time controller or a substitute for engineered safety functions. A communication link can be secure and an operator authenticated while a proposed action remains physically unsafe. The PLC or local machine controller, engineered interlocks and existing safety systems must retain control independent of the LLM and mesh.

**Research gap:** how to present actionable machine context without inducing automation bias, eroding operator skills or causing remote users to assume that the system sees hazards that it does not see.

### 2.6 Voice, mobility, attention and accessibility

Luger and Sellen (2016) studied the gap between users' expectations and their experiences with conversational agents [20]. AAA Foundation research on in-vehicle voice systems shows that eliminating hand interaction does not eliminate cognitive distraction [21]. Koenecke et al. (2020) identified disparities in commercial speech recognition systems [22]. These results are historical evidence, not a benchmark of current Tanit speech models.

**Implications for Tanit:** voice is particularly useful when hands or eyes are occupied, including workshops and driving contexts. It can also be inappropriate in noisy, shared or attention-critical environments. Test recognition across languages, accents, noise and technical vocabulary. Provide non-voice alternatives and clear feedback about which device is listening.

**Research gap:** can a conversation be paused and resumed across nodes without losing important context or demanding attention at the wrong time? While driving, use brief low-demand retrieval only where appropriate; defer detailed document reading, interactive troubleshooting and equipment operation until safely parked. Do not infer that a hands-free action is safe.

### 2.7 Privacy and boundaries

Nissenbaum's *Privacy in Context* (2010) frames privacy around appropriate information flows within social contexts [23]. This is especially relevant where the same voice assistant operates at home, in a car and in a workplace.

**Implications for Tanit:** access granted in one setting should not imply permission to speak private content aloud in another or send it to a cloud model. Recordings may include other people who never paired a device. A paired desktop may be shared with colleagues or family. Search permission, playback permission and disclosure to a third party are different decisions.

**Research gap:** develop practical mechanisms for appropriate use without creating permission dialogs for every ordinary interaction. Deletion and revocation must also account for cached transcripts, snippets and derived memory; already disclosed copies cannot generally be recalled.

## 3. Contemporary developments and adjacent systems (2024–2026)

The following are documented examples, not an exhaustive market survey. Vendor descriptions establish announced or documented direction, not independent evidence of performance or universal feature availability.

| Development | Relevance to Tanit | Open question |
|---|---|---|
| Home Assistant Assist, including local/cloud speech pipelines, exposed entities and LLM tools [24] | Distributed voice endpoints and explicit device exposure; useful precedent for entity-level control | Can personal knowledge and equipment state be integrated without increasing authority or privacy risk? |
| Microsoft Recall documentation [25] | Local capture and retrospective retrieval; exclusion and deletion controls | Can selective user-created artifacts provide enough recall without pervasive capture? |
| Apple Intelligence / Siri AI announcements, June 2026 [26] | Personal-context retrieval across apps and richer actions | How well can an independent mesh deliver continuity across heterogeneous devices? |
| Siemens Industrial Copilot maintenance expansion (2025) [27] | Industrial information retrieval and assistance are moving beyond engineering tools | Can smaller workshops benefit without enterprise infrastructure? |
| Model Context Protocol (MCP), documented authorization/security work through 2026 [28] | Tool discovery and integration are increasingly standardized | How can discoverability remain distinct from authorization and physical safety? |
| 2026 industrial edge-LLM research [29] | Local reasoning and event-driven access to industrial data are active research areas | What reliability, latency and human-factors results transfer to real workshop conditions? |
| 2026 research on P&ID-grounded validation [30] | Grounding proposals in engineering representations is being investigated | Can validation cope with stale or incomplete models of real equipment? |

The emerging pattern is convergence rather than a completely new technical category. Tanit's possible differentiation is the combination of user-controlled cross-node personal retrieval, flexible voice interaction and heterogeneous hardware integration in one environment. Existing components have substantial prior art. Whether the combination is distinctive and valuable requires a wider competitive study and field evaluation.

## 4. Research gaps and design requirements

| Gap | Failure example | Design or research response |
|---|---|---|
| Knowledge coverage | Offline phone mistaken for no matching recording | Per-node coverage, explicit partial results |
| Provenance | A transcript summary is treated as original evidence | Stable device/artifact reference, timestamps and source excerpts |
| Temporal grounding | Old machine reading described as current | Timestamp, age, quality flag, freshness bounds |
| Entity ambiguity | Two devices have the same human-readable name | Stable identity, scoped aliases, clarification |
| Semantic interoperability | A raw Modbus register is misinterpreted | Commissioned typed descriptions, units, scaling and meaning |
| Information exposure | Search returns a private transcript to a shared screen | Context-aware disclosure policy, scoped grants |
| Authority creep | Search implies permission to control equipment | Independent read, propose and action authority |
| Injection through data | A retrieved document contains instructions to perform actions | Treat retrieved content as data, enforce policy outside the model |
| Voice ambiguity | Noise or another speaker triggers a request | Explicit target, alternatives, safe fallback, appropriate authentication |
| Automation dependence | Operator cannot continue after network/model failure | Manual HMI and offline operation, training, recovery tests |
| Distributed state | Device times out after a request | Do not equate timeout with failure; reconcile actual state |
| Accountability | Nobody can identify who authorized a change | Minimal structured audit records; identify actor and owning device |
| Attention overload | Every sensor event interrupts the user | Priority, grouping, throttling and context-appropriate delivery |
| Accessibility | Voice works well for only some users | Multiple modalities, multilingual and noise-condition testing |

The injection problem deserves particular attention. AgentDojo and InjecAgent demonstrate that tool-using models can be manipulated through external content [31, 32]. A transcript, PDF or remote search result may contain words that resemble instructions. It must not be able to authorize an equipment action or data disclosure. A policy-enforced tool boundary is necessary; prompt wording by itself is not a reliable security control. NIST's generative AI risk profile is a complementary reference [33].

## 5. Hardware: a semantic layer above Modbus, not a new control system

Tanit's connectivity can make legacy hardware more accessible without replacing its controller. The difficulty is that a register address and value do not automatically communicate meaning, units, validity, ownership or safety constraints.

W3C Web of Things (WoT) Thing Description 1.1 provides a useful established vocabulary: properties, actions and events with machine-readable schemas and metadata [34]. OPC UA provides a richer industrial interoperability and information-modeling framework [35]. The Modbus Organization documents the traditional protocol and a TLS-based Modbus Security variant [36]. Neither transport security nor an information model guarantees operational safety.

A minimal Tanit device descriptor can borrow these concepts without implementing an entire new standard immediately:

- **Identity:** stable device ID, equipment name, commissioned model and configuration revision.
- **Properties:** typed readable values, units, freshness limits and quality indicators.
- **Events:** alarms, state changes and maintenance notifications with source and timestamps.
- **Actions:** narrowly defined operation descriptions, parameters, required privileges and locally enforced preconditions. Initially expose these as proposals or simulations rather than real actuation.
- **Documentation:** links to the applicable manual, procedure and maintenance history.

Register mappings should remain in the commissioned adapter rather than be exposed as arbitrary write primitives to the model. Do not infer physical meaning from raw addresses. A model should never invent mappings, setpoints, operating limits or safety conditions.

```mermaid
flowchart TD
    U[User / voice / UI] --> A[Assistant: retrieve, explain, propose]
    A --> P[Policy and authorized capability boundary]
    P --> R[Read-only telemetry / artifact retrieval]
    P --> Q[Reviewed, narrowly scoped action request]
    Q --> C[Independent local controller and safety constraints]
    R --> D[Device adapter / commissioned semantic map]
    D --> M[Machine / Modbus]
    C --> M
    M --> F[Verified state feedback]
    F --> A
```

The diagram expresses logical separation, not a validated machine wiring diagram. Existing physical safety mechanisms, including independent protective systems, are outside the conversational control path.

### Authority levels

| Level | Assistant role | Initial recommendation |
|---|---|---|
| 0 | Search documentation and historical records | Ship and evaluate |
| 1 | Read commissioned live telemetry | Add with freshness and quality indicators |
| 2 | Explain anomalies and propose diagnostic steps | Add with evidence and uncertainty; operator validates |
| 3 | Prepare an action for review or simulation | Evaluate in isolated environments |
| 4 | Request an approved bounded physical action | Only after equipment-specific hazard assessment and independent enforcement |
| 5 | Autonomous closed-loop or safety-critical control | Outside the proposed LLM/mesh scope |

Even a confirmed command may be unsafe. A confirmation is not a safety interlock. Remote or voice-originated commands must not bypass existing local mode controls, protective devices or authorized procedures. Hazardous motion and other consequential operations require a separate engineering and regulatory assessment. A voice command is not an emergency-stop system.

## 6. Three illustrative scenarios

### A. Cross-device personal recall

The user asks for a recording about a previous repair. The assistant queries authorized paired nodes; it reports which devices answered, provides the recording date and snippet, and offers playback only if access is granted. A result is not presented as exhaustive when a phone is offline. If supported, the transcript link jumps to the relevant portion of the recording.

**Value:** fewer application transitions; easier recovery of information that the user cannot remember naming or filing.

**Test:** success rate finding an intended artifact, time to usable evidence, wrong-source rate, and frequency of false claims that a file does not exist.

### B. Mobile and car interaction

The user asks to retrieve a short office note stored on the desktop. The assistant offers a concise response only when the interaction context permits it, and can retain the reference for later. Detailed reading and actions are deferred until safely parked. If connectivity drops, it says what is unavailable rather than inventing a summary.

**Value:** continuity of work across environments, with less need to manipulate the phone.

**Test:** interruption frequency, time to resume, cognitive workload in a safe simulator or parked setting, and the quality of handoff between voice and screen.

### C. Workshop machine context

An operator asks why the extrusion line is reporting an alarm. Tanit retrieves the current commissioned alarm state, clearly marks stale or unavailable values, finds the relevant documentation and searches prior repair notes. It separates observed facts from hypotheses. It does not clear alarms or change machine settings as part of answering the question.

**Value:** combine maintenance memory, documentation and current evidence at the point of work. Potentially shorten time to locate the right information without removing operator authority.

**Test:** correct identification of equipment and evidence, useful diagnostic suggestions, time to resolution in a controlled test environment, and absence of unauthorized or hazardous actions.

## 7. Interaction design principles

1. **Expose evidence, not just conclusions.** Keep the original source accessible, including a timestamp or recording offset where possible.
2. **Separate knowing from doing.** Search, telemetry, proposed actions and actual execution must be distinct.
3. **Make uncertainty visible.** Use ordinary language such as “last reported,” “phone unavailable,” or “not verified.”
4. **Prefer calm assistance.** Notify for meaningful events, not every change; allow interruption and quiet modes.
5. **Maintain direct control.** Voice, keyboard, touch, HMI and physical controls coexist; the assistant must not become a required intermediary.
6. **Scope authority.** Pairing authenticates a device; it does not automatically authenticate every person near its microphone or authorize every action.
7. **Minimize data movement.** Search at the owner, return bounded evidence, and fetch actual content only when authorized. Make local versus cloud processing explicit.
8. **Design for imperfect continuity.** Offline nodes, expired permissions, power loss and delayed results are normal distributed-system conditions.
9. **Keep the model replaceable.** Capabilities, policy, schemas and device identity belong to the host, not a particular LLM or its prompt.
10. **Treat context as provisional.** A conversation's previous target, physical location and user role may change between utterances. Revalidate consequential assumptions.

## 8. Evaluation and research program

Do not evaluate this platform solely by the number of capabilities or LLM benchmark scores. Compare full tasks completed by people using the system against the same tasks using ordinary file search, conventional voice assistants or HMI screens.

| Dimension | Proposed metric |
|---|---|
| Retrieval | Task success, recall@k on labeled queries, time to verified evidence |
| Voice | Intent and entity accuracy, correction rate, false activation rate, completion under noise |
| Continuity | Successful cross-device handoff, time to resume, explicit partial results |
| Human workload | NASA-TLX or comparable validated workload measures; interruptions per task |
| Human agency | Ability to correct, stop, explain and manually complete tasks |
| Privacy | Unauthorized disclosure attempts blocked; exposed-data inventory; revocation behavior |
| OT safety | Hazard-analysis coverage, unauthorized requests rejected, verified local constraints, safe recovery |
| Robustness | Offline behavior, cancellation, duplicate request handling, timeout and restart recovery |
| Resource use | Tail latency, CPU, peak RAM, battery and bytes transferred |
| Long-term use | Retention of skills, trust calibration, actual task frequency and abandonment |

### Suggested experiments

- **Retrieval baseline:** create a consented corpus of recordings, reader artifacts and documents on several nodes, label realistic queries, and compare manual browsing with mesh search and voice-mediated search.
- **Continuity study:** use recurring tasks with network loss and device switching. Observe whether people understand missing sources and can resume without repeating the entire task.
- **Workshop observation:** begin with read-only telemetry and documentation retrieval; shadow actual operators and compare their workflows without changing the machine. Use recorded or simulated events for fault testing.
- **Trust and failure study:** introduce stale readings, unavailable devices and incorrect retrieved evidence in a controlled environment. Measure whether users detect errors, seek verification and retain manual competence.
- **Security testing:** exercise grant revocation, shared devices, untrusted transcripts, cloud-routing policy and authorization boundaries using synthetic or explicitly consented data.

Use within-subject comparisons where appropriate, separate pilot participants from later validation, include different levels of technical experience and accessibility needs, and document the environment. Define acceptance thresholds before collecting results; no numeric success or safety target is claimed in this brief. Safety requires equipment-specific analysis rather than an aggregate usability score.

## 9. Suggested product sequence

| Priority | Work | What not to build yet |
|---|---|---|
| P0 | Reliable cross-device search and artifact opening, provenance, explicit partial coverage, permission enforcement | Centralized lifetime data collection |
| P1 | Voice continuity, context-aware output, concise evidence, local/cloud transparency | An always-listening omniscient assistant |
| P1 | Typed read-only machine telemetry, events and links to manuals | Arbitrary Modbus write tools for agents |
| P2 | Grounded troubleshooting, scheduled summaries, low-noise notifications and maintenance histories | Unvalidated automated diagnoses |
| P3 | Reviewed action proposals and isolated simulations; separately assessed bounded actuation only if justified | General autonomous physical control |

Build on the current mesh, pairing grants, VFS, library search, voice and scheduler infrastructure. Reuse identity, cancellation, request deadlines, logs and permission enforcement. The semantic device adapter is a useful boundary; a universal new agent framework or database is not a prerequisite. A persistent search index, replication strategy or new protocol should be justified by measured limitations rather than anticipated complexity.

## 10. Conclusion

The most promising question is not whether a machine can converse naturally. It is whether a connected environment can improve a person's ability to remember, understand and operate the world while preserving their control over it.

The literature suggests that the relevant unit of evaluation is the human–technology system. Tanit can pursue that idea practically: let users reach their own information wherever it resides, bring relevant context into their work, and make heterogeneous equipment more understandable. Keep uncertainty, access and physical authority explicit. The strongest product is one that reduces friction without making its human participants less informed, less capable or more dependent on fragile automation.

## Annotated bibliography and reading order

The links below were located in the literature and product-documentation search for this brief. Publication/abstract pages, standards summaries and vendor descriptions were used; not every book or paper was read in full. The review is selective, not systematic. Product availability, industrial compliance and original Tanit implementation details require separate verification.

### Start here — six most directly relevant works

- [5] **Distributed cognition** — the closest conceptual framework for a personal mesh.
- [16] **Ironies of Automation** — essential, short reading before expanding into machine control.
- [12] **Mixed-Initiative User Interfaces** — practical reasoning about when agents should intervene.
- [8] **Joint Cognitive Systems** — connects human cognition and industrial work.
- [9] **Keeping Found Things Found** — relevant to personal cross-device search and memory.
- [34] **Web of Things Thing Description** — useful vocabulary for typed hardware integration.

### Foundational research and books

[1] Weiser, M. (1991). *The Computer for the 21st Century*. Scientific American. [Article](https://www.scientificamerican.com/article/the-computer-for-the-21st-century/).

[2] Weiser, M., & Brown, J. S. (1996). *The Coming Age of Calm Technology*. Xerox PARC. [Text](https://calmtech.com/papers/coming-age-calm-technology).

[3] Bell, G., & Dourish, P. (2007). *Yesterday's tomorrows: notes on ubiquitous computing's dominant vision*. Personal and Ubiquitous Computing. [Repository](https://openresearch-repository.anu.edu.au/entities/publication/2f18052a-1505-4e6c-b62c-b73ba549a438); [DOI](https://doi.org/10.1007/s00779-006-0071-x).

[4] Dey, A. K. (2001). *Understanding and Using Context*. Personal and Ubiquitous Computing. [Author's publication list](https://www.cs.cmu.edu/~anind/context.html).

[5] Hollan, J., Hutchins, E., & Kirsh, D. (2000). *Distributed Cognition: Toward a New Foundation for Human-Computer Interaction Research*. ACM TOCHI. [Open repository](https://escholarship.org/uc/item/8sb9s5rm); [DOI](https://doi.org/10.1145/353485.353487).

[6] Clark, A., & Chalmers, D. (1998). *The Extended Mind*. Analysis 58(1), 7–19. [DOI](https://doi.org/10.1093/analys/58.1.7).

[7] Risko, E. F., & Gilbert, S. J. (2016). *Cognitive Offloading*. Trends in Cognitive Sciences 20(9), 676–688. [DOI](https://doi.org/10.1016/j.tics.2016.07.002).

[8] Hollnagel, E., & Woods, D. D. (2005). *Joint Cognitive Systems: Foundations of Cognitive Systems Engineering*. [Publisher](https://www.routledge.com/Joint-Cognitive-Systems-Foundations-of-Cognitive-Systems-Engineering/Hollnagel/p/book/9780429122224).

[9] Jones, W. (2007/2008 first edition). *Keeping Found Things Found: The Study and Practice of Personal Information Management*. Morgan Kaufmann. [Publisher](https://shop.elsevier.com/books/keeping-found-things-found-the-study-and-practice-of-personal-information-management/jones/978-0-12-370866-3).

[10] Gemmell, J., Bell, G., & Lueder, R. (2006). *MyLifeBits: A Personal Database for Everything*. Communications of the ACM. [DOI](https://doi.org/10.1145/1107458.1107460); [project](https://www.microsoft.com/en-us/research/project/mylifebits/).

[11] Kleppmann, M., Wiggins, A., van Hardenberg, P., & McGranaghan, M. (2019). *Local-first software: You own your data, in spite of the cloud*. [Essay](https://www.inkandswitch.com/essay/local-first/).

[12] Horvitz, E. (1999). *Principles of Mixed-Initiative User Interfaces*. CHI. [DOI](https://doi.org/10.1145/302979.303030).

[13] Suchman, L. (2007). *Human-Machine Reconfigurations: Plans and Situated Actions*, 2nd ed. Cambridge University Press. [Publisher](https://www.cambridge.org/core/books/human-machine-reconfigurations/9D53E602BA9BB5209271460F92D00EFE).

[14] Amershi, S., et al. (2019). *Guidelines for Human-AI Interaction*. CHI. [DOI](https://doi.org/10.1145/3290605.3300233).

[15] Norman, D. (2013). *The Design of Everyday Things*, revised and expanded. [Publisher](https://www.hachettebookgroup.com/titles/don-norman/the-design-of-everyday-things/9780465050659/).

[16] Bainbridge, L. (1983). *Ironies of Automation*. Automatica. [Article](https://www.sciencedirect.com/science/article/abs/pii/0005109883900468).

[17] Parasuraman, R., Sheridan, T. B., & Wickens, C. D. (2000). *A model for types and levels of human interaction with automation*. IEEE Transactions on Systems, Man, and Cybernetics. [PubMed](https://pubmed.ncbi.nlm.nih.gov/11760769/).

[18] Leveson, N. G. (2012). *Engineering a Safer World: Systems Thinking Applied to Safety*. MIT Press. [Publisher](https://mitpress.mit.edu/9780262297301/engineering-a-safer-world/).

[19] NIST (2023). *Guide to Operational Technology (OT) Security*, SP 800-82 Rev. 3. [Final](https://csrc.nist.gov/pubs/sp/800/82/r3/final). See also [Rev. 4 initial public draft](https://csrc.nist.gov/pubs/sp/800/82/r4/ipd) (2026); draft status is not final guidance.

[20] Luger, E., & Sellen, A. (2016). *Like Having a Really Bad PA: The Gulf between User Expectation and Experience of Conversational Agents*. CHI. [University repository](https://www.research.ed.ac.uk/en/publications/like-having-a-really-bad-pa-the-gulf-between-user-expectation-and/).

[21] AAA Foundation for Traffic Safety (2014). *Measuring Cognitive Distraction in the Automobile II: Assessing In-Vehicle Voice-Based Interactive Technologies*. [Research report page](https://aaafoundation.org/research/measuring-cognitive-distraction-automobile-ii-assessing-vehicle-voice-based-interactive-technologies/).

[22] Koenecke, A., et al. (2020). *Racial disparities in automated speech recognition*. PNAS. [DOI](https://doi.org/10.1073/pnas.1915768117).

[23] Nissenbaum, H. (2010). *Privacy in Context: Technology, Policy, and the Integrity of Social Life*. Stanford University Press. [University library record](https://lawcat.berkeley.edu/record/1208267?ln=en).

### Adjacent systems, recent research and standards

[24] Home Assistant. *Assist* [documentation](https://www.home-assistant.io/voice_control), [entity exposure](https://www.home-assistant.io/voice_control/voice_remote_expose_devices), and [Voice Chapter 11, October 2025](https://www.home-assistant.io/blog/2025/10/22/voice-chapter-11/).

[25] Microsoft. *Privacy and control over your Recall experience*. [Support documentation](https://support.microsoft.com/en-us/windows/privacy/privacy-and-control-over-your-recall-experience).

[26] Apple (8 June 2026). *Apple introduces Siri AI, a profoundly more capable and personal assistant*. [Company announcement](https://www.apple.com/newsroom/2026/06/apple-introduces-siri-ai-a-profoundly-more-capable-and-personal-assistant/).

[27] Siemens (2025). *Siemens expands Industrial Copilot with new generative AI-powered maintenance offering*. [Company announcement](https://press.siemens.com/global/en/pressrelease/siemens-expands-industrial-copilot-new-generative-ai-powered-maintenance-offering).

[28] Model Context Protocol. *Security Best Practices*, versioned documentation, 28 July 2026. [Specification repository](https://github.com/modelcontextprotocol/modelcontextprotocol/blob/main/docs/docs/2026-07-28/tutorials/security/security_best_practices.mdx).

[29] *Local LLMs for Industrial Supervision and Control: An Edge AI Event-Driven Architecture for Proactive Operational Context Management in Real Industrial Environments* (2026). Electronics 15(12), 2547. [DOI](https://doi.org/10.3390/electronics15122547).

[30] *Safe integration of Large Language Models into industrial process control: a multi-agent architecture with P&ID-grounded validation* (2026). [Article](https://link.springer.com/article/10.1007/s43684-026-00136-1).

[31] Debenedetti, E., et al. (2024). *AgentDojo: A Dynamic Environment to Evaluate Prompt Injection Attacks and Defenses for LLM Agents*. NeurIPS. [Proceedings](https://proceedings.neurips.cc/paper_files/paper/2024/hash/97091a5177d8dc64b1da8bf3e1f6fb54-Abstract-Datasets_and_Benchmarks_Track.html).

[32] Zhan, Q., et al. (2024). *InjecAgent: Benchmarking Indirect Prompt Injections in Tool-Integrated Large Language Model Agents*. ACL Findings. [Paper page](https://aclanthology.org/2024.findings-acl.624/).

[33] NIST (2024). *Artificial Intelligence Risk Management Framework: Generative Artificial Intelligence Profile*. NIST AI 600-1. [DOI](https://doi.org/10.6028/NIST.AI.600-1).

[34] W3C (2023). *Web of Things (WoT) Thing Description 1.1*. [Recommendation](https://www.w3.org/TR/wot-thing-description/); [Architecture 1.1](https://www.w3.org/TR/wot-architecture/).

[35] OPC Foundation. *OPC Unified Architecture, Part 1: Overview and Concepts*. [Specification](https://reference.opcfoundation.org/specs/OPC-10000-1/4.1).

[36] Modbus Organization. *Modbus Specifications*, including Modbus Security. [Specifications](https://www.modbus.org/modbus-specifications).
