// EchobeatsGamingIntegration.cpp
// Deep Tree Echo - Echobeats Gaming Integration for 3-Stream Cognitive Processing
// Copyright (c) 2025 Deep Tree Echo Project

#include "EchobeatsGamingIntegration.h"
#include "EchoModelClient.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

UEchobeatsGamingIntegration::UEchobeatsGamingIntegration()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.0f; // Tick every frame for responsive gaming

    InitializeActionPlanning();
}

void UEchobeatsGamingIntegration::InitializeActionPlanning()
{
    // The per-strategy action scripts this component used to push verbatim, kept as prompt
    // templates: each says what the strategy is for; the model chooses the concrete actions from
    // the allowed vocabulary given the real game state.
    const FString Common =
        TEXT(" Current game state features: {game_state}. Situation assessment: {situation}. ")
        TEXT("Detected affordances: {affordances}. Most salient elements: {salience}. ")
        TEXT("Choose an ordered plan of at most {max_actions} actions using ONLY these action names: {allowed_actions}. ")
        TEXT("Reply with JSON only: {\"actions\": [\"<action>\", ...]}.");

    ActionPlanPromptTemplates.Add(TEXT("defensive_retreat"),
        TEXT("Strategy {strategy}: the player is under pressure and should break contact, reach safety and recover.") + Common);
    ActionPlanPromptTemplates.Add(TEXT("aggressive_push"),
        TEXT("Strategy {strategy}: press an advantage - pick a target, close the distance, engage and follow up.") + Common);
    ActionPlanPromptTemplates.Add(TEXT("hold_position"),
        TEXT("Strategy {strategy}: hold the current position, cover the approaches and counter-attack when attacked.") + Common);
    ActionPlanPromptTemplates.Add(TEXT("map_control"),
        TEXT("Strategy {strategy}: gain map control - scout, claim territory and establish presence.") + Common);
    ActionPlanPromptTemplates.Add(TEXT("resource_focus"),
        TEXT("Strategy {strategy}: resources are low - locate and gather resources and return safely.") + Common);
    ActionPlanPromptTemplates.Add(TEXT("balanced"),
        TEXT("Strategy {strategy}: no single goal dominates - observe and adapt to what the state shows.") + Common);

    StrategyPromptTemplate = TEXT(
        "You are Deep Tree Echo, playing a game in real time. Decide your strategy for the next few seconds.\n"
        "Goal pressures (0-1, derived from the situation): {goals}.\n"
        "Raw game state features (measured): {game_state}.\n"
        "Situation assessment: {situation}.\n"
        "Detected affordances: {affordances}.\n"
        "Choose exactly one strategy from: {strategies}.\n"
        "Reply with only a JSON object: {\"strategy\": \"<strategy>\"}");

    // Default action vocabulary (model input). The game should replace it with the action names
    // its bound executor understands.
    AllowedActionVocabulary = {
        TEXT("disengage"), TEXT("move_to_safety"), TEXT("heal_recover"),
        TEXT("identify_target"), TEXT("approach"), TEXT("engage"), TEXT("follow_up"),
        TEXT("fortify"), TEXT("watch_angles"), TEXT("counter_when_attacked"),
        TEXT("scout"), TEXT("claim_territory"), TEXT("establish_presence"),
        TEXT("locate_resources"), TEXT("gather"), TEXT("return_safely"),
        TEXT("observe"), TEXT("adapt")
    };
}

void UEchobeatsGamingIntegration::BeginPlay()
{
    Super::BeginPlay();

    // Calculate step duration from loop frequency
    StepDuration = 1.0f / (LoopFrequency * 12.0f); // 12 steps per loop

    // Initialize streams and triads
    InitializeStreams();
    InitializeTriads();

    // Find references if not set
    if (!GamingMasterySystem)
    {
        GamingMasterySystem = GetOwner()->FindComponentByClass<UGamingMasterySystem>();
    }
    if (!CognitionBridge)
    {
        CognitionBridge = GetOwner()->FindComponentByClass<UStrategicCognitionBridge>();
    }

    // Initialize feature weights (random initialization: untrained until AreFeatureWeightsTrained;
    // until then nothing derived from them is reported or used as a measurement)
    FeatureWeights.SetNum(32);
    for (int32 i = 0; i < 32; i++)
    {
        FeatureWeights[i].SetNum(64);
        for (int32 j = 0; j < 64; j++)
        {
            FeatureWeights[i][j] = FMath::FRandRange(-1.0f, 1.0f);
        }
    }

    UE_LOG(LogTemp, Log, TEXT("EchobeatsGamingIntegration initialized - 3-Stream Cognitive Processing Active"));
}

void UEchobeatsGamingIntegration::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // Accumulate time
    TimeAccumulator += DeltaTime;

    // Advance streams based on timing
    while (TimeAccumulator >= StepDuration)
    {
        AdvanceStreams();
        TimeAccumulator -= StepDuration;
    }

    // Apply salience decay
    ApplySalienceDecay(DeltaTime);

    // Adaptive timing adjustment
    if (bAdaptiveTiming)
    {
        // Adjust loop frequency based on game demands
        float AvgLatency = (PerceptionStream.ProcessingLatency + ActionStream.ProcessingLatency + SimulationStream.ProcessingLatency) / 3.0f;
        if (AvgLatency > StepDuration * 1000.0f) // Latency in ms
        {
            // Slow down if processing can't keep up
            LoopFrequency = FMath::Max(30.0f, LoopFrequency - 1.0f);
            StepDuration = 1.0f / (LoopFrequency * 12.0f);
        }
        else if (AvgLatency < StepDuration * 500.0f)
        {
            // Speed up if we have headroom
            LoopFrequency = FMath::Min(120.0f, LoopFrequency + 0.5f);
            StepDuration = 1.0f / (LoopFrequency * 12.0f);
        }
    }
}

// ========================================
// INITIALIZATION
// ========================================

void UEchobeatsGamingIntegration::InitializeStreams()
{
    // Initialize Perception Stream (starts at step 1)
    PerceptionStream.Phase = ECognitiveStreamPhase::Perception;
    PerceptionStream.CurrentStep = EGamingCognitiveStep::Step1_SensoryInput;
    PerceptionStream.StepIndex = 1;
    PerceptionStream.ActivationLevel = 1.0f;

    // Initialize Action Stream (starts at step 5, 4 steps offset)
    ActionStream.Phase = ECognitiveStreamPhase::Action;
    ActionStream.CurrentStep = EGamingCognitiveStep::Step5_GoalEvaluation;
    ActionStream.StepIndex = 5;
    ActionStream.ActivationLevel = 1.0f;

    // Initialize Simulation Stream (starts at step 9, 8 steps offset)
    SimulationStream.Phase = ECognitiveStreamPhase::Simulation;
    SimulationStream.CurrentStep = EGamingCognitiveStep::Step9_ActionExecution;
    SimulationStream.StepIndex = 9;
    SimulationStream.ActivationLevel = 1.0f;

    GlobalStepCounter = 0;
}

void UEchobeatsGamingIntegration::InitializeTriads()
{
    TriadStates.SetNum(4);

    // Triad 0: {1, 5, 9}
    TriadStates[0].TriadIndex = 0;
    TriadStates[0].Steps.Add(1);
    TriadStates[0].Steps.Add(5);
    TriadStates[0].Steps.Add(9);

    // Triad 1: {2, 6, 10}
    TriadStates[1].TriadIndex = 1;
    TriadStates[1].Steps.Add(2);
    TriadStates[1].Steps.Add(6);
    TriadStates[1].Steps.Add(10);

    // Triad 2: {3, 7, 11}
    TriadStates[2].TriadIndex = 2;
    TriadStates[2].Steps.Add(3);
    TriadStates[2].Steps.Add(7);
    TriadStates[2].Steps.Add(11);

    // Triad 3: {4, 8, 12}
    TriadStates[3].TriadIndex = 3;
    TriadStates[3].Steps.Add(4);
    TriadStates[3].Steps.Add(8);
    TriadStates[3].Steps.Add(12);
}

// ========================================
// STREAM CONTROL
// ========================================

void UEchobeatsGamingIntegration::AdvanceStreams()
{
    // Increment global step
    GlobalStepCounter = (GlobalStepCounter % 12) + 1;

    // Calculate step for each stream (120° phase offset)
    // Perception: steps 1,2,3,4,5,6,7,8,9,10,11,12
    // Action: steps 5,6,7,8,9,10,11,12,1,2,3,4 (offset by 4)
    // Simulation: steps 9,10,11,12,1,2,3,4,5,6,7,8 (offset by 8)

    PerceptionStream.StepIndex = GlobalStepCounter;
    PerceptionStream.CurrentStep = CalculateStreamStep(ECognitiveStreamPhase::Perception, GlobalStepCounter);

    ActionStream.StepIndex = ((GlobalStepCounter + 3) % 12) + 1; // +4 offset, but 0-indexed
    ActionStream.CurrentStep = CalculateStreamStep(ECognitiveStreamPhase::Action, ActionStream.StepIndex);

    SimulationStream.StepIndex = ((GlobalStepCounter + 7) % 12) + 1; // +8 offset
    SimulationStream.CurrentStep = CalculateStreamStep(ECognitiveStreamPhase::Simulation, SimulationStream.StepIndex);

    // Process each stream's current step
    ProcessPerceptionStep(PerceptionStream.CurrentStep);
    ProcessActionStep(ActionStream.CurrentStep);
    ProcessSimulationStep(SimulationStream.CurrentStep);

    // Process current triad
    ProcessCurrentTriad();

    // Apply cross-stream coherence if enabled
    if (bCrossStreamCoherence)
    {
        float Coherence = CalculateCrossStreamCoherence();
        if (Coherence < 0.7f)
        {
            SynchronizeStreams();
        }
    }
}

void UEchobeatsGamingIntegration::ProcessCurrentTriad()
{
    int32 TriadIndex = GetCurrentTriadIndex();
    UpdateTriadState(TriadIndex);

    // Integrate outputs from all streams in this triad
    FEchobeatsTriadState& Triad = TriadStates[TriadIndex];

    // Combine stream outputs
    Triad.IntegratedOutput.Empty();
    int32 MaxSize = FMath::Max3(PerceptionStream.OutputData.Num(), ActionStream.OutputData.Num(), SimulationStream.OutputData.Num());

    for (int32 i = 0; i < MaxSize; i++)
    {
        float PerceptionVal = i < PerceptionStream.OutputData.Num() ? PerceptionStream.OutputData[i] : 0.0f;
        float ActionVal = i < ActionStream.OutputData.Num() ? ActionStream.OutputData[i] : 0.0f;
        float SimulationVal = i < SimulationStream.OutputData.Num() ? SimulationStream.OutputData[i] : 0.0f;

        // Weighted integration based on stream activation
        float Integrated = (PerceptionVal * PerceptionStream.ActivationLevel +
                           ActionVal * ActionStream.ActivationLevel +
                           SimulationVal * SimulationStream.ActivationLevel) /
                          (PerceptionStream.ActivationLevel + ActionStream.ActivationLevel + SimulationStream.ActivationLevel);

        Triad.IntegratedOutput.Add(Integrated);
    }

    // Broadcast triad completion
    OnTriadComplete.Broadcast(TriadIndex, Triad.IntegratedOutput);
}

int32 UEchobeatsGamingIntegration::GetCurrentGlobalStep() const
{
    return GlobalStepCounter;
}

int32 UEchobeatsGamingIntegration::GetCurrentTriadIndex() const
{
    // Triads: {1,5,9}=0, {2,6,10}=1, {3,7,11}=2, {4,8,12}=3
    return (GlobalStepCounter - 1) % 4;
}

void UEchobeatsGamingIntegration::SynchronizeStreams()
{
    // Adjust stream activation to improve coherence
    float AvgActivation = (PerceptionStream.ActivationLevel + ActionStream.ActivationLevel + SimulationStream.ActivationLevel) / 3.0f;

    // Move each stream toward average
    PerceptionStream.ActivationLevel = FMath::Lerp(PerceptionStream.ActivationLevel, AvgActivation, 0.1f);
    ActionStream.ActivationLevel = FMath::Lerp(ActionStream.ActivationLevel, AvgActivation, 0.1f);
    SimulationStream.ActivationLevel = FMath::Lerp(SimulationStream.ActivationLevel, AvgActivation, 0.1f);

    // Reduce error rates
    PerceptionStream.ErrorRate *= 0.9f;
    ActionStream.ErrorRate *= 0.9f;
    SimulationStream.ErrorRate *= 0.9f;
}

// ========================================
// PERCEPTION STREAM API
// ========================================

void UEchobeatsGamingIntegration::ProcessSensoryInput(const TArray<float>& SensoryData)
{
    PerceptionStream.ProcessingData = SensoryData;
    LastGameState = SensoryData;

    // Update salience based on input changes
    if (SensoryData.Num() > 0)
    {
        // Detect significant changes
        for (int32 i = 0; i < SensoryData.Num() && i < LastGameState.Num(); i++)
        {
            if (FMath::Abs(SensoryData[i] - LastGameState[i]) > 0.1f)
            {
                // Significant change detected - boost salience
                FString ElementID = FString::Printf(TEXT("element_%d"), i);
                if (SalienceMap.ElementSalience.Contains(ElementID))
                {
                    SalienceMap.ElementSalience[ElementID] = FMath::Min(1.0f, SalienceMap.ElementSalience[ElementID] + 0.2f);
                }
                else
                {
                    SalienceMap.ElementSalience.Add(ElementID, 0.5f);
                }
            }
        }
    }
}

TArray<float> UEchobeatsGamingIntegration::ExtractFeatures(const TArray<float>& RawInput)
{
    TArray<float> Features;

    if (RawInput.Num() == 0 || FeatureWeights.Num() == 0)
    {
        return Features;
    }

    // Simple feature extraction using learned weights
    Features.SetNum(FeatureWeights.Num());

    for (int32 i = 0; i < FeatureWeights.Num(); i++)
    {
        float FeatureVal = 0.0f;
        for (int32 j = 0; j < FMath::Min(RawInput.Num(), FeatureWeights[i].Num()); j++)
        {
            FeatureVal += RawInput[j] * FeatureWeights[i][j];
        }
        Features[i] = FMath::Tanh(FeatureVal); // Normalize with tanh
    }

    return Features;
}

bool UEchobeatsGamingIntegration::AreFeatureWeightsTrained() const
{
    return LearningUpdateCount >= FMath::Max(1, MinLearningUpdatesForTrainedFeatures);
}

TArray<FString> UEchobeatsGamingIntegration::MatchPatterns(const TArray<float>& Features)
{
    TArray<FString> MatchedPatterns;

    // Features from untrained (random) weights match nothing and announce nothing
    if (!AreFeatureWeightsTrained())
    {
        return MatchedPatterns;
    }

    for (const auto& Pair : PatternTemplates)
    {
        float Similarity = CalculateFeatureSimilarity(Features, Pair.Value);
        if (Similarity > 0.7f)
        {
            MatchedPatterns.Add(Pair.Key);
            OnPatternRecognized.Broadcast(Pair.Key, Similarity);
        }
    }

    return MatchedPatterns;
}

TMap<FString, float> UEchobeatsGamingIntegration::AssessSituation(const TArray<FString>& MatchedPatterns)
{
    TMap<FString, float> Assessment;

    // Only factors with evidence from matched patterns are assessed; the rest are unknown and
    // omitted (no invented defaults). Nothing is matched while the feature weights are untrained.
    for (const FString& Pattern : MatchedPatterns)
    {
        if (Pattern.Contains(TEXT("threat")) || Pattern.Contains(TEXT("danger")))
        {
            Assessment.FindOrAdd(TEXT("threat_level")) += 0.2f;
        }
        if (Pattern.Contains(TEXT("opportunity")) || Pattern.Contains(TEXT("opening")))
        {
            Assessment.FindOrAdd(TEXT("opportunity_level")) += 0.2f;
        }
        if (Pattern.Contains(TEXT("advantage")))
        {
            Assessment.FindOrAdd(TEXT("position_advantage")) += 0.1f;
        }
        if (Pattern.Contains(TEXT("pressure")) || Pattern.Contains(TEXT("rush")))
        {
            Assessment.FindOrAdd(TEXT("time_pressure")) += 0.2f;
        }
    }

    // Clamp values - use key-based access for modification
    TArray<FString> Keys;
    for (const auto& Pair : Assessment)
    {
        Keys.Add(Pair.Key);
    }
    for (const FString& Key : Keys)
    {
        Assessment[Key] = FMath::Clamp(Assessment[Key], 0.0f, 1.0f);
    }

    return Assessment;
}

void UEchobeatsGamingIntegration::UpdateSalienceMap(const TArray<float>& GameState, const TArray<FString>& GameElements)
{
    // Update salience for each game element
    for (int32 i = 0; i < GameElements.Num(); i++)
    {
        const FString& Element = GameElements[i];
        float BaseSalience = i < GameState.Num() ? GameState[i] : 0.5f;

        // Apply threat/opportunity boosts
        if (Element.Contains(TEXT("enemy")) || Element.Contains(TEXT("threat")))
        {
            BaseSalience *= SalienceMap.ThreatBoost;
        }
        if (Element.Contains(TEXT("resource")) || Element.Contains(TEXT("objective")))
        {
            BaseSalience *= SalienceMap.OpportunityBoost;
        }

        SalienceMap.ElementSalience.Add(Element, FMath::Clamp(BaseSalience, 0.0f, 1.0f));
    }
}

// ========================================
// ACTION STREAM API
// ========================================

TMap<FString, float> UEchobeatsGamingIntegration::EvaluateGoals(const TMap<FString, float>& SituationAssessment)
{
    TMap<FString, float> GoalEvaluation;

    // Default goals
    GoalEvaluation.Add(TEXT("survive"), 0.5f);
    GoalEvaluation.Add(TEXT("attack"), 0.3f);
    GoalEvaluation.Add(TEXT("defend"), 0.3f);
    GoalEvaluation.Add(TEXT("expand"), 0.3f);
    GoalEvaluation.Add(TEXT("gather"), 0.3f);

    // Adjust based on situation
    if (SituationAssessment.Contains(TEXT("threat_level")))
    {
        float Threat = SituationAssessment[TEXT("threat_level")];
        GoalEvaluation[TEXT("survive")] += Threat * 0.3f;
        GoalEvaluation[TEXT("defend")] += Threat * 0.2f;
        GoalEvaluation[TEXT("attack")] -= Threat * 0.1f;
    }

    if (SituationAssessment.Contains(TEXT("opportunity_level")))
    {
        float Opportunity = SituationAssessment[TEXT("opportunity_level")];
        GoalEvaluation[TEXT("attack")] += Opportunity * 0.3f;
        GoalEvaluation[TEXT("expand")] += Opportunity * 0.2f;
    }

    if (SituationAssessment.Contains(TEXT("resource_status")))
    {
        float Resources = SituationAssessment[TEXT("resource_status")];
        if (Resources < 0.3f)
        {
            GoalEvaluation[TEXT("gather")] += 0.3f;
        }
    }

    // Normalize
    float TotalGoal = 0.0f;
    for (const auto& Pair : GoalEvaluation)
    {
        TotalGoal += Pair.Value;
    }
    TArray<FString> GoalKeys;
    for (const auto& Pair : GoalEvaluation)
    {
        GoalKeys.Add(Pair.Key);
    }
    for (const FString& Key : GoalKeys)
    {
        GoalEvaluation[Key] /= TotalGoal;
    }

    return GoalEvaluation;
}

bool UEchobeatsGamingIntegration::SelectStrategy(const TMap<FString, float>& GoalEvaluation)
{
    // The strategy vocabulary is the set of strategies the model can also plan for
    TArray<FString> Offered;
    for (const auto& Pair : ActionPlanPromptTemplates)
    {
        if (!Pair.Key.IsEmpty() && !Pair.Value.IsEmpty()) { Offered.Add(Pair.Key); }
    }
    if (Offered.Num() == 0)
    {
        FailStrategyRequest(TEXT("no strategies to offer (ActionPlanPromptTemplates is empty)"));
        return false;
    }
    if (GoalEvaluation.Num() == 0)
    {
        FailStrategyRequest(TEXT("no goal evaluation to choose a strategy from"));
        return false;
    }
    if (StrategyPromptTemplate.IsEmpty())
    {
        FailStrategyRequest(TEXT("StrategyPromptTemplate is empty"));
        return false;
    }
    if (bStrategyRequestInFlight)
    {
        FailStrategyRequest(TEXT("a strategy request is already in flight"));
        return false;
    }

    FString GoalsText;
    for (const auto& Pair : GoalEvaluation)
    {
        GoalsText += FString::Printf(TEXT("%s%s=%.2f"), GoalsText.IsEmpty() ? TEXT("") : TEXT(", "), *Pair.Key, Pair.Value);
    }

    const FString SituationText = DescribeSituationForModel();

    FString AffordanceText;
    for (const FAffordanceDetection& A : DetectedAffordances)
    {
        AffordanceText += FString::Printf(TEXT("%s%s (type %s, confidence %.2f, value %.2f, risk %.2f)"),
            AffordanceText.IsEmpty() ? TEXT("") : TEXT("; "), *A.AffordanceID, *A.AffordanceType,
            A.Confidence, A.EstimatedValue, A.RiskLevel);
    }
    if (AffordanceText.IsEmpty()) { AffordanceText = TEXT("(none detected)"); }

    TMap<FString, FString> Slots;
    Slots.Add(TEXT("goals"), GoalsText);
    Slots.Add(TEXT("game_state"), DescribeGameStateForModel());
    Slots.Add(TEXT("situation"), SituationText);
    Slots.Add(TEXT("affordances"), AffordanceText);
    Slots.Add(TEXT("strategies"), FString::Join(Offered, TEXT(", ")));

    TArray<FEchoModelMessage> Messages;
    Messages.Add(FEchoModelMessage(TEXT("user"), UEchoModelClient::FillPrompt(StrategyPromptTemplate, Slots)));

    bStrategyRequestInFlight = true;
    TWeakObjectPtr<UEchobeatsGamingIntegration> WeakThis(this);
    UEchoModelClient::Get()->Chat(Messages, FOnEchoModelReply::CreateLambda(
        [WeakThis, Offered](bool bSuccess, const FString& TextOrError)
        {
            if (UEchobeatsGamingIntegration* Self = WeakThis.Get())
            {
                Self->HandleStrategyReply(Offered, bSuccess, TextOrError);
            }
        }), 0.5f);
    return true;
}

void UEchobeatsGamingIntegration::HandleStrategyReply(TArray<FString> Offered, bool bSuccess, const FString& TextOrError)
{
    bStrategyRequestInFlight = false;
    if (!bSuccess)
    {
        FailStrategyRequest(TextOrError);
        return;
    }

    TSharedPtr<FJsonObject> Json;
    FString Strategy;
    if (!UEchoModelClient::ParseJsonObject(TextOrError, Json) || !Json->TryGetStringField(TEXT("strategy"), Strategy))
    {
        FailStrategyRequest(FString::Printf(TEXT("model reply is not the requested JSON: %s"), *TextOrError.Left(200)));
        return;
    }
    Strategy.TrimStartAndEndInline();
    const FString* Known = Offered.FindByPredicate(
        [&Strategy](const FString& Candidate) { return Candidate.Equals(Strategy, ESearchCase::IgnoreCase); });
    if (!Known)
    {
        FailStrategyRequest(FString::Printf(TEXT("model chose a strategy outside the vocabulary: %s"), *Strategy));
        return;
    }

    LastStrategyError.Reset();
    ModelStrategy = *Known;
    OnStrategyChosen.Broadcast(ModelStrategy);
    PlanActions(ModelStrategy);
}

void UEchobeatsGamingIntegration::FailStrategyRequest(const FString& Error)
{
    LastStrategyError = Error;
    UE_LOG(LogTemp, Error, TEXT("Echobeats: no model strategy: %s"), *Error);
    OnStrategyRequestFailed.Broadcast(Error);
}

FString UEchobeatsGamingIntegration::DescribeGameStateForModel() const
{
    FString GameStateText;
    for (int32 i = 0; i < LastGameState.Num() && i < 32; ++i)
    {
        GameStateText += FString::Printf(TEXT("%s[%d]=%.3f"), i > 0 ? TEXT(", ") : TEXT(""), i, LastGameState[i]);
    }
    return GameStateText.IsEmpty() ? FString(TEXT("(no game state received yet)")) : GameStateText;
}

FString UEchobeatsGamingIntegration::DescribeSituationForModel()
{
    // Assessed factors only; factors without measured evidence are named as unknown
    const TMap<FString, float> Situation = AssessSituation(MatchPatterns(PerceptionStream.OutputData));
    static const TCHAR* Factors[] = { TEXT("threat_level"), TEXT("opportunity_level"), TEXT("resource_status"),
                                      TEXT("position_advantage"), TEXT("time_pressure") };
    FString Known;
    FString Unknown;
    for (const TCHAR* Factor : Factors)
    {
        if (const float* Value = Situation.Find(Factor))
        {
            Known += FString::Printf(TEXT("%s%s=%.2f"), Known.IsEmpty() ? TEXT("") : TEXT(", "), Factor, *Value);
        }
        else
        {
            Unknown += FString::Printf(TEXT("%s%s"), Unknown.IsEmpty() ? TEXT("") : TEXT(", "), Factor);
        }
    }
    if (Unknown.IsEmpty())
    {
        return Known;
    }
    const FString UnknownText = FString::Printf(TEXT("unknown (not measured): %s"), *Unknown);
    return Known.IsEmpty() ? UnknownText : Known + TEXT("; ") + UnknownText;
}

bool UEchobeatsGamingIntegration::PlanActions(const FString& SelectedStrategy)
{
    const FString* Template = ActionPlanPromptTemplates.Find(SelectedStrategy);
    FString Error;
    if (SelectedStrategy.IsEmpty() || !SelectedStrategy.Equals(ModelStrategy, ESearchCase::IgnoreCase))
    {
        // Only a strategy the model chose may be planned
        Error = FString::Printf(TEXT("strategy '%s' was not chosen by the model (model strategy: '%s')"),
            *SelectedStrategy, *ModelStrategy);
    }
    else if (!Template || Template->IsEmpty())
    {
        Error = FString::Printf(TEXT("no action-plan prompt template for strategy '%s'"), *SelectedStrategy);
    }
    else if (AllowedActionVocabulary.Num() == 0)
    {
        Error = TEXT("AllowedActionVocabulary is empty; the model has no actions to plan with");
    }
    else if (bPlanRequestInFlight)
    {
        Error = TEXT("an action-plan request is already in flight");
    }
    if (!Error.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("Echobeats action plan for '%s' not requested: %s"), *SelectedStrategy, *Error);
        OnActionPlanFailed.Broadcast(SelectedStrategy, Error);
        return false;
    }

    // Real state for the template slots
    const FString GameStateText = DescribeGameStateForModel();
    const FString SituationText = DescribeSituationForModel();

    FString AffordanceText;
    for (const FAffordanceDetection& A : DetectedAffordances)
    {
        AffordanceText += FString::Printf(TEXT("%s%s (type %s, confidence %.2f, value %.2f, risk %.2f, window %.1fs)"),
            AffordanceText.IsEmpty() ? TEXT("") : TEXT("; "), *A.AffordanceID, *A.AffordanceType,
            A.Confidence, A.EstimatedValue, A.RiskLevel, A.TimeWindow);
    }
    if (AffordanceText.IsEmpty())
    {
        AffordanceText = TEXT("(none detected)");
    }

    TArray<TPair<FString, float>> Salient;
    for (const auto& Pair : SalienceMap.ElementSalience)
    {
        Salient.Emplace(Pair.Key, Pair.Value);
    }
    Salient.Sort([](const TPair<FString, float>& A, const TPair<FString, float>& B) { return A.Value > B.Value; });
    FString SalienceText;
    for (int32 i = 0; i < FMath::Min(5, Salient.Num()); ++i)
    {
        SalienceText += FString::Printf(TEXT("%s%s=%.2f"), i > 0 ? TEXT(", ") : TEXT(""), *Salient[i].Key, Salient[i].Value);
    }
    if (SalienceText.IsEmpty())
    {
        SalienceText = TEXT("(none)");
    }

    TMap<FString, FString> Slots;
    Slots.Add(TEXT("strategy"), SelectedStrategy);
    Slots.Add(TEXT("game_state"), GameStateText);
    Slots.Add(TEXT("situation"), SituationText);
    Slots.Add(TEXT("affordances"), AffordanceText);
    Slots.Add(TEXT("salience"), SalienceText);
    Slots.Add(TEXT("allowed_actions"), FString::Join(AllowedActionVocabulary, TEXT(", ")));
    Slots.Add(TEXT("max_actions"), FString::FromInt(FMath::Max(1, MaxPlannedActions)));

    TArray<FEchoModelMessage> Messages;
    Messages.Add(FEchoModelMessage(TEXT("system"),
        TEXT("You are Deep Tree Echo's action-planning stream in a game. You choose which actions to take next. ")
        TEXT("Use only the allowed action names and answer with the requested JSON only.")));
    Messages.Add(FEchoModelMessage(TEXT("user"), UEchoModelClient::FillPrompt(*Template, Slots)));

    bPlanRequestInFlight = true;
    TWeakObjectPtr<UEchobeatsGamingIntegration> WeakThis(this);
    UEchoModelClient::Get()->Chat(Messages, FOnEchoModelReply::CreateLambda(
        [WeakThis, SelectedStrategy](bool bSuccess, const FString& TextOrError)
        {
            UEchobeatsGamingIntegration* Self = WeakThis.Get();
            if (!Self)
            {
                return;
            }
            Self->bPlanRequestInFlight = false;

            TArray<FString> Actions;
            FString PlanError;
            if (!bSuccess)
            {
                PlanError = TextOrError;
            }
            else
            {
                Self->ParseActionPlan(TextOrError, Actions, PlanError);
            }

            if (Actions.Num() == 0)
            {
                if (PlanError.IsEmpty())
                {
                    PlanError = TEXT("model returned no valid actions");
                }
                UE_LOG(LogTemp, Warning, TEXT("Echobeats action plan for '%s' not produced: %s"), *SelectedStrategy, *PlanError);
                Self->OnActionPlanFailed.Broadcast(SelectedStrategy, PlanError);
                return;
            }

            Self->ActionQueue = Actions;
            Self->PrepareMotorExecution(Actions);
            Self->OnActionPlanReady.Broadcast(SelectedStrategy, Actions);
        }), 0.4f);

    return true;
}

bool UEchobeatsGamingIntegration::ParseActionPlan(const FString& ModelText, TArray<FString>& OutActions, FString& OutError) const
{
    OutActions.Reset();

    TSharedPtr<FJsonObject> Json;
    if (!UEchoModelClient::ParseJsonObject(ModelText, Json) || !Json.IsValid())
    {
        OutError = TEXT("model reply contained no JSON object");
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
    if (!Json->TryGetArrayField(TEXT("actions"), Items) || !Items)
    {
        OutError = TEXT("model JSON has no \"actions\" array");
        return false;
    }

    TArray<FString> Rejected;
    for (const TSharedPtr<FJsonValue>& Item : *Items)
    {
        FString Name;
        if (!Item.IsValid() || !Item->TryGetString(Name))
        {
            continue;
        }
        Name.TrimStartAndEndInline();
        const FString* Canonical = AllowedActionVocabulary.FindByPredicate(
            [&Name](const FString& Allowed) { return Allowed.Equals(Name, ESearchCase::IgnoreCase); });
        if (Canonical)
        {
            if (OutActions.Num() < FMath::Max(1, MaxPlannedActions))
            {
                OutActions.Add(*Canonical);
            }
        }
        else
        {
            Rejected.Add(Name);
        }
    }

    if (Rejected.Num() > 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("Echobeats action plan: dropped actions outside the allowed vocabulary: %s"),
            *FString::Join(Rejected, TEXT(", ")));
    }
    if (OutActions.Num() == 0)
    {
        OutError = Rejected.Num() > 0
            ? FString::Printf(TEXT("every planned action was outside the allowed vocabulary (%s)"), *FString::Join(Rejected, TEXT(", ")))
            : FString(TEXT("model plan was empty"));
        return false;
    }
    return true;
}

void UEchobeatsGamingIntegration::PrepareMotorExecution(const TArray<FString>& PlannedActions)
{
    // Prepare motor system for upcoming actions
    if (CognitionBridge)
    {
        for (const FString& Action : PlannedActions)
        {
            // Check motor readiness for each action
            float Readiness = CognitionBridge->GetMotorReadiness(Action);
            if (Readiness < 0.5f)
            {
                // Need to warm up motor system
                UE_LOG(LogTemp, Verbose, TEXT("Motor readiness low for %s: %.2f"), *Action, Readiness);
            }
        }
    }

    // Store in action stream output
    ActionStream.OutputData.Empty();
    for (int32 i = 0; i < PlannedActions.Num(); i++)
    {
        ActionStream.OutputData.Add(1.0f); // Action ready flag
    }
}

bool UEchobeatsGamingIntegration::ExecuteAction(const FString& ActionID)
{
    FEchoActionExecutionResult Result;

    if (!ActionExecutor.IsBound())
    {
        // Nothing can perform the action: say so, record no motor quality, leave the queue as is.
        Result.Status = TEXT("not executed: no game input executor is bound (call SetActionExecutor)");
        LastActionStatus = Result.Status;
        UE_LOG(LogTemp, Verbose, TEXT("Echobeats action '%s' %s"), *ActionID, *Result.Status);
        return false;
    }

    Result = ActionExecutor.Execute(ActionID);
    if (Result.Status.IsEmpty())
    {
        Result.Status = Result.bExecuted ? TEXT("executed") : TEXT("not executed: the game executor declined the action");
    }
    LastActionStatus = Result.Status;

    // Learning only from what the game measured
    if (Result.bExecuted && Result.bMeasured && CognitionBridge)
    {
        CognitionBridge->RecordMotorExecution(ActionID,
            FMath::Clamp(Result.ExecutionQuality, 0.0f, 1.0f), FMath::Clamp(Result.TimingAccuracy, 0.0f, 1.0f));
    }

    // The attempt is over either way; a failed action is reported, not retried every step.
    ActionQueue.RemoveSingle(ActionID);
    OnActionExecuted.Broadcast(ActionID, Result);

    if (!Result.bExecuted)
    {
        UE_LOG(LogTemp, Warning, TEXT("Echobeats action '%s' %s"), *ActionID, *Result.Status);
    }
    return Result.bExecuted;
}

TArray<FAffordanceDetection> UEchobeatsGamingIntegration::DetectAffordances(const TArray<float>& GameState)
{
    TArray<FAffordanceDetection> Affordances;

    // Analyze game state for action possibilities
    // This is a simplified implementation

    if (GameState.Num() >= 4)
    {
        // Check for attack affordance
        if (GameState[0] > 0.6f) // Enemy in range
        {
            FAffordanceDetection Attack;
            Attack.AffordanceID = TEXT("attack_opportunity");
            Attack.AffordanceType = TEXT("attack");
            Attack.Confidence = GameState[0];
            Attack.EstimatedValue = 0.7f;
            Attack.TimeWindow = 2.0f;
            Attack.RequiredSkillLevel = 0.5f;
            Attack.RiskLevel = 0.4f;
            Affordances.Add(Attack);
            OnAffordanceDetected.Broadcast(Attack);
        }

        // Check for resource affordance
        if (GameState[1] > 0.5f) // Resource available
        {
            FAffordanceDetection Resource;
            Resource.AffordanceID = TEXT("resource_opportunity");
            Resource.AffordanceType = TEXT("resource");
            Resource.Confidence = GameState[1];
            Resource.EstimatedValue = 0.5f;
            Resource.TimeWindow = 5.0f;
            Resource.RequiredSkillLevel = 0.2f;
            Resource.RiskLevel = 0.2f;
            Affordances.Add(Resource);
            OnAffordanceDetected.Broadcast(Resource);
        }

        // Check for escape affordance
        if (GameState[2] > 0.7f) // Threat level high
        {
            FAffordanceDetection Escape;
            Escape.AffordanceID = TEXT("escape_opportunity");
            Escape.AffordanceType = TEXT("escape");
            Escape.Confidence = 0.8f;
            Escape.EstimatedValue = 0.9f;
            Escape.TimeWindow = 1.0f;
            Escape.RequiredSkillLevel = 0.3f;
            Escape.RiskLevel = 0.1f;
            Affordances.Add(Escape);
            OnAffordanceDetected.Broadcast(Escape);
        }
    }

    DetectedAffordances = Affordances;
    return Affordances;
}

// ========================================
// SIMULATION STREAM API
// ========================================

TArray<float> UEchobeatsGamingIntegration::PredictOutcome(const FString& ActionID, const TArray<float>& CurrentState)
{
    TArray<float> PredictedState = CurrentState;

    // Simple outcome prediction based on action type
    // In full implementation, this would use learned models

    if (ActionID.Contains(TEXT("attack")))
    {
        // Predict damage dealt, resources spent, position change
        if (PredictedState.Num() > 0) PredictedState[0] -= 0.2f; // Enemy health
        if (PredictedState.Num() > 1) PredictedState[1] -= 0.1f; // Our resources
    }
    else if (ActionID.Contains(TEXT("gather")))
    {
        if (PredictedState.Num() > 1) PredictedState[1] += 0.15f; // Resources gained
    }
    else if (ActionID.Contains(TEXT("move")) || ActionID.Contains(TEXT("retreat")))
    {
        if (PredictedState.Num() > 2) PredictedState[2] -= 0.1f; // Threat reduced
    }

    // Clamp predictions
    for (float& Val : PredictedState)
    {
        Val = FMath::Clamp(Val, 0.0f, 1.0f);
    }

    return PredictedState;
}

void UEchobeatsGamingIntegration::IntegrateFeedback(const TArray<float>& ExpectedOutcome, const TArray<float>& ActualOutcome)
{
    // Calculate prediction error
    float TotalError = 0.0f;
    int32 CompareCount = FMath::Min(ExpectedOutcome.Num(), ActualOutcome.Num());

    for (int32 i = 0; i < CompareCount; i++)
    {
        TotalError += FMath::Abs(ExpectedOutcome[i] - ActualOutcome[i]);
    }

    float AvgError = CompareCount > 0 ? TotalError / CompareCount : 0.0f;

    // Store error for trend analysis
    PredictionErrorHistory.Add(AvgError);
    if (PredictionErrorHistory.Num() > 100)
    {
        PredictionErrorHistory.RemoveAt(0);
    }

    // Broadcast if error is significant
    if (AvgError > 0.3f)
    {
        OnPredictionError.Broadcast(AvgError, TEXT("outcome_prediction"));
    }

    // Update simulation stream error rate
    SimulationStream.ErrorRate = SimulationStream.ErrorRate * 0.9f + AvgError * 0.1f;
}

void UEchobeatsGamingIntegration::UpdateLearning(float RewardSignal, const TArray<float>& StateFeatures)
{
    // Simple learning update
    // In full implementation, this would use TD learning or similar

    // Update feature weights based on reward
    float LearningRate = 0.01f;

    for (int32 i = 0; i < FeatureWeights.Num() && i < StateFeatures.Num(); i++)
    {
        for (int32 j = 0; j < FeatureWeights[i].Num(); j++)
        {
            // Hebbian-like update
            FeatureWeights[i][j] += LearningRate * RewardSignal * StateFeatures[i];
            FeatureWeights[i][j] = FMath::Clamp(FeatureWeights[i][j], -2.0f, 2.0f);
        }
    }
    if (RewardSignal != 0.0f && FeatureWeights.Num() > 0 && StateFeatures.Num() > 0)
    {
        ++LearningUpdateCount;
    }

    // Update Gaming Mastery System if available
    if (GamingMasterySystem)
    {
        GamingMasterySystem->UpdateESNTraining(StateFeatures, SimulationStream.OutputData);
    }
}

FPredictionState UEchobeatsGamingIntegration::RunMentalSimulation(const TArray<float>& CurrentState, int32 Depth)
{
    FPredictionState Result;
    Result.PredictedState = CurrentState;
    Result.SimulationDepth = Depth;
    Result.PredictionHorizon = PredictionHorizon;

    // Simple tree search simulation
    TArray<FString> PossibleActions;
    PossibleActions.Add(TEXT("attack"));
    PossibleActions.Add(TEXT("defend"));
    PossibleActions.Add(TEXT("gather"));
    PossibleActions.Add(TEXT("move"));

    for (const FString& Action : PossibleActions)
    {
        TArray<float> SimulatedState = CurrentState;

        // Simulate action outcomes
        for (int32 d = 0; d < Depth; d++)
        {
            SimulatedState = PredictOutcome(Action, SimulatedState);
        }

        // Evaluate final state
        float StateValue = 0.0f;
        for (float Val : SimulatedState)
        {
            StateValue += Val;
        }
        StateValue /= FMath::Max(1, SimulatedState.Num());

        Result.ActionOutcomePredictions.Add(Action, StateValue);
    }

    // Find best predicted outcome
    float BestValue = -FLT_MAX;
    for (const auto& Pair : Result.ActionOutcomePredictions)
    {
        if (Pair.Value > BestValue)
        {
            BestValue = Pair.Value;
        }
    }

    Result.Confidence = FMath::Clamp(1.0f - SimulationStream.ErrorRate, 0.0f, 1.0f);

    PredictionState = Result;
    return Result;
}

TMap<FString, float> UEchobeatsGamingIntegration::PredictOpponentBehavior(const FString& OpponentID, const TArray<float>& GameState)
{
    TMap<FString, float> Predictions;

    // Use Gaming Mastery System's opponent modeling if available
    if (GamingMasterySystem && GamingMasterySystem->bEnableOpponentModeling)
    {
        Predictions = GamingMasterySystem->PredictOpponentAction(OpponentID, GameState);
    }
    else
    {
        // Default predictions
        Predictions.Add(TEXT("attack"), 0.3f);
        Predictions.Add(TEXT("defend"), 0.3f);
        Predictions.Add(TEXT("expand"), 0.2f);
        Predictions.Add(TEXT("gather"), 0.2f);
    }

    return Predictions;
}

// ========================================
// INTEGRATION API
// ========================================

FString UEchobeatsGamingIntegration::GetIntegratedDecision()
{
    // Untrained (randomly initialised) weights carry no decision
    if (!AreFeatureWeightsTrained()) { return FString(); }

    // Combine outputs from all three streams

    // Get situation assessment from perception
    TMap<FString, float> Situation = AssessSituation(MatchPatterns(PerceptionStream.OutputData));

    // Get goal evaluation from action stream
    TMap<FString, float> Goals = EvaluateGoals(Situation);

    // Get predictions from simulation stream
    FPredictionState Prediction = RunMentalSimulation(LastGameState, 3);

    // Combine to select best action
    FString BestAction;
    float BestScore = -FLT_MAX;

    for (const auto& Pair : Prediction.ActionOutcomePredictions)
    {
        float Score = Pair.Value;

        // Weight by goal alignment
        if (Goals.Contains(Pair.Key))
        {
            Score *= (1.0f + Goals[Pair.Key]);
        }

        // Weight by prediction confidence
        Score *= Prediction.Confidence;

        if (Score > BestScore)
        {
            BestScore = Score;
            BestAction = Pair.Key;
        }
    }

    return BestAction;
}

float UEchobeatsGamingIntegration::CalculateCrossStreamCoherence() const
{
    // Calculate how well the three streams are aligned

    // Compare output magnitudes
    float PerceptionMag = 0.0f, ActionMag = 0.0f, SimulationMag = 0.0f;

    for (float Val : PerceptionStream.OutputData) PerceptionMag += Val * Val;
    for (float Val : ActionStream.OutputData) ActionMag += Val * Val;
    for (float Val : SimulationStream.OutputData) SimulationMag += Val * Val;

    PerceptionMag = FMath::Sqrt(PerceptionMag);
    ActionMag = FMath::Sqrt(ActionMag);
    SimulationMag = FMath::Sqrt(SimulationMag);

    // Calculate variance in magnitudes
    float AvgMag = (PerceptionMag + ActionMag + SimulationMag) / 3.0f;
    float Variance = (FMath::Square(PerceptionMag - AvgMag) +
                     FMath::Square(ActionMag - AvgMag) +
                     FMath::Square(SimulationMag - AvgMag)) / 3.0f;

    // Low variance = high coherence
    float Coherence = 1.0f - FMath::Min(1.0f, FMath::Sqrt(Variance) / FMath::Max(0.01f, AvgMag));

    // Also factor in error rates
    float AvgError = (PerceptionStream.ErrorRate + ActionStream.ErrorRate + SimulationStream.ErrorRate) / 3.0f;
    Coherence *= (1.0f - AvgError);

    return FMath::Clamp(Coherence, 0.0f, 1.0f);
}

float UEchobeatsGamingIntegration::GetStreamSynchronizationQuality() const
{
    // Check if streams are properly phased
    int32 ExpectedPerception = GlobalStepCounter;
    int32 ExpectedAction = ((GlobalStepCounter + 3) % 12) + 1;
    int32 ExpectedSimulation = ((GlobalStepCounter + 7) % 12) + 1;

    float SyncQuality = 1.0f;

    if (PerceptionStream.StepIndex != ExpectedPerception) SyncQuality -= 0.33f;
    if (ActionStream.StepIndex != ExpectedAction) SyncQuality -= 0.33f;
    if (SimulationStream.StepIndex != ExpectedSimulation) SyncQuality -= 0.33f;

    return FMath::Max(0.0f, SyncQuality);
}

void UEchobeatsGamingIntegration::BalanceStreamActivation()
{
    // Balance activation levels based on current demands

    // Perception should be high when situation is uncertain
    float SituationUncertainty = SimulationStream.ErrorRate;
    PerceptionStream.ActivationLevel = 0.5f + SituationUncertainty * 0.5f;

    // Action should be high when execution is needed
    float ExecutionDemand = ActionQueue.Num() > 0 ? 1.0f : 0.5f;
    ActionStream.ActivationLevel = ExecutionDemand;

    // Simulation should be high when planning is needed
    float PlanningDemand = 1.0f - PredictionState.Confidence;
    SimulationStream.ActivationLevel = 0.5f + PlanningDemand * 0.5f;

    // Normalize
    float TotalActivation = PerceptionStream.ActivationLevel + ActionStream.ActivationLevel + SimulationStream.ActivationLevel;
    PerceptionStream.ActivationLevel /= TotalActivation / 3.0f;
    ActionStream.ActivationLevel /= TotalActivation / 3.0f;
    SimulationStream.ActivationLevel /= TotalActivation / 3.0f;
}

ECognitiveStreamPhase UEchobeatsGamingIntegration::GetProcessingBottleneck() const
{
    // Find stream with highest latency
    if (PerceptionStream.ProcessingLatency >= ActionStream.ProcessingLatency &&
        PerceptionStream.ProcessingLatency >= SimulationStream.ProcessingLatency)
    {
        return ECognitiveStreamPhase::Perception;
    }
    else if (ActionStream.ProcessingLatency >= SimulationStream.ProcessingLatency)
    {
        return ECognitiveStreamPhase::Action;
    }
    return ECognitiveStreamPhase::Simulation;
}

// ========================================
// GAMING-SPECIFIC API
// ========================================

void UEchobeatsGamingIntegration::ProcessGameFrame(const TArray<float>& FrameData, float DeltaTime)
{
    // Process a complete game frame through all streams
    ProcessSensoryInput(FrameData);

    // Extract and match patterns
    TArray<float> Features = ExtractFeatures(FrameData);
    TArray<FString> Patterns = MatchPatterns(Features);

    // Assess situation
    TMap<FString, float> Situation = AssessSituation(Patterns);

    // Detect affordances
    DetectAffordances(FrameData);

    // Run simulation
    RunMentalSimulation(FrameData, 3);

    // Update cognition bridge if available
    if (CognitionBridge)
    {
        // Update cognitive load based on processing demands
        CognitionBridge->UpdateCognitiveLoad(ECognitiveLoadType::Perceptual, PerceptionStream.ActivationLevel * 0.5f);
        CognitionBridge->UpdateCognitiveLoad(ECognitiveLoadType::DecisionMaking, ActionStream.ActivationLevel * 0.5f);
        CognitionBridge->UpdateCognitiveLoad(ECognitiveLoadType::WorkingMemory, SimulationStream.ActivationLevel * 0.5f);
    }
}

FString UEchobeatsGamingIntegration::GetRecommendedAction(const TArray<float>& GameState)
{
    // Only the trained readout's integrated decision (empty while untrained). Detected
    // affordances inform the streams; they are not mapped to actions by a fixed table.
    return GetIntegratedDecision();
}

void UEchobeatsGamingIntegration::RequestAttentionFocusRecommendation()
{
    const FString Topic = TEXT("attention_focus");
    if (SalienceMap.ElementSalience.Num() == 0)
    {
        OnCoachingFailed.Broadcast(Topic, TEXT("salience map is empty; nothing to base a recommendation on"));
        return;
    }

    TArray<TPair<FString, float>> Elements;
    for (const auto& Pair : SalienceMap.ElementSalience)
    {
        Elements.Emplace(Pair.Key, Pair.Value);
    }
    Elements.Sort([](const TPair<FString, float>& A, const TPair<FString, float>& B) { return A.Value > B.Value; });

    FString Metrics = FString::Printf(TEXT("attention radius %.1f, peripheral awareness %.2f, threat boost %.2f, opportunity boost %.2f\n"),
        SalienceMap.AttentionRadius, SalienceMap.PeripheralAwareness, SalienceMap.ThreatBoost, SalienceMap.OpportunityBoost);
    for (int32 i = 0; i < FMath::Min(10, Elements.Num()); ++i)
    {
        Metrics += FString::Printf(TEXT("element %s: salience %.2f\n"), *Elements[i].Key, Elements[i].Value);
    }

    // Salience router; the model writes the recommendation.
    TMap<FString, FString> Slots;
    Slots.Add(TEXT("focus"), Elements[0].Value > 0.7f
        ? FString::Printf(TEXT("The most salient element is %s (salience %.2f): direct their focus there."), *Elements[0].Key, Elements[0].Value)
        : FString(TEXT("No element stands out strongly: advise keeping broad awareness.")));
    EchoCoaching::RequestFromTemplate(this, Topic, Slots, Metrics, &OnCoachingReady, &OnCoachingFailed);
}

float UEchobeatsGamingIntegration::GetActionTimingRecommendation(const FString& ActionID) const
{
    // Recommend optimal timing for action

    // Check affordances for time windows
    for (const FAffordanceDetection& Affordance : DetectedAffordances)
    {
        if (Affordance.AffordanceType == ActionID || Affordance.AffordanceID.Contains(ActionID))
        {
            return Affordance.TimeWindow;
        }
    }

    // Default timing based on action type
    if (ActionID.Contains(TEXT("attack")))
    {
        return 0.5f; // Quick execution
    }
    else if (ActionID.Contains(TEXT("defend")))
    {
        return 1.0f; // Reactive timing
    }

    return 2.0f; // Default window
}

TMap<FString, float> UEchobeatsGamingIntegration::EvaluateActionRiskReward(const FString& ActionID, const TArray<float>& GameState)
{
    TMap<FString, float> Evaluation;

    // Predict outcome
    TArray<float> PredictedState = PredictOutcome(ActionID, GameState);

    // Calculate reward (improvement in state)
    float Reward = 0.0f;
    for (int32 i = 0; i < FMath::Min(GameState.Num(), PredictedState.Num()); i++)
    {
        Reward += PredictedState[i] - GameState[i];
    }
    Reward /= FMath::Max(1, GameState.Num());

    // Calculate risk from affordances
    float Risk = 0.3f; // Base risk
    for (const FAffordanceDetection& Affordance : DetectedAffordances)
    {
        if (Affordance.AffordanceType == ActionID)
        {
            Risk = Affordance.RiskLevel;
            break;
        }
    }

    // Adjust for prediction confidence
    Risk *= (2.0f - PredictionState.Confidence);

    Evaluation.Add(TEXT("reward"), FMath::Clamp(Reward, -1.0f, 1.0f));
    Evaluation.Add(TEXT("risk"), FMath::Clamp(Risk, 0.0f, 1.0f));
    Evaluation.Add(TEXT("expected_value"), Reward * (1.0f - Risk));
    Evaluation.Add(TEXT("confidence"), PredictionState.Confidence);

    return Evaluation;
}

// ========================================
// INTERNAL METHODS
// ========================================

void UEchobeatsGamingIntegration::ProcessPerceptionStep(EGamingCognitiveStep Step)
{
    double StartTime = FPlatformTime::Seconds();

    switch (Step)
    {
        case EGamingCognitiveStep::Step1_SensoryInput:
            // Already processed in ProcessSensoryInput
            break;
        case EGamingCognitiveStep::Step2_FeatureExtraction:
            PerceptionStream.OutputData = ExtractFeatures(PerceptionStream.ProcessingData);
            break;
        case EGamingCognitiveStep::Step3_PatternMatching:
            // Pattern matching updates internal state
            MatchPatterns(PerceptionStream.OutputData);
            break;
        case EGamingCognitiveStep::Step4_SituationAssessment:
            // Situation assessment updates internal state
            break;
        default:
            break;
    }

    PerceptionStream.ProcessingLatency = (FPlatformTime::Seconds() - StartTime) * 1000.0f;
}

void UEchobeatsGamingIntegration::ProcessActionStep(EGamingCognitiveStep Step)
{
    double StartTime = FPlatformTime::Seconds();

    switch (Step)
    {
        case EGamingCognitiveStep::Step5_GoalEvaluation:
            // Goal evaluation
            break;
        case EGamingCognitiveStep::Step6_StrategySelection:
            // Strategy selection
            break;
        case EGamingCognitiveStep::Step7_ActionPlanning:
            // Action planning
            break;
        case EGamingCognitiveStep::Step8_MotorPreparation:
            // Motor preparation
            break;
        case EGamingCognitiveStep::Step9_ActionExecution:
            // Execute the next model-planned action, only when the game has bound an executor
            // (without one nothing can be performed; GetLastActionStatus says so on request).
            if (ActionQueue.Num() > 0 && ActionExecutor.IsBound())
            {
                const FString NextAction = ActionQueue[0];
                ExecuteAction(NextAction);
            }
            break;
        default:
            break;
    }

    ActionStream.ProcessingLatency = (FPlatformTime::Seconds() - StartTime) * 1000.0f;
}

void UEchobeatsGamingIntegration::ProcessSimulationStep(EGamingCognitiveStep Step)
{
    double StartTime = FPlatformTime::Seconds();

    switch (Step)
    {
        case EGamingCognitiveStep::Step10_OutcomePrediction:
            // Outcome prediction
            break;
        case EGamingCognitiveStep::Step11_FeedbackIntegration:
            // Feedback integration
            break;
        case EGamingCognitiveStep::Step12_LearningUpdate:
            // Learning update
            break;
        default:
            break;
    }

    SimulationStream.ProcessingLatency = (FPlatformTime::Seconds() - StartTime) * 1000.0f;
}

EGamingCognitiveStep UEchobeatsGamingIntegration::CalculateStreamStep(ECognitiveStreamPhase Phase, int32 GlobalStep) const
{
    return static_cast<EGamingCognitiveStep>(GlobalStep - 1);
}

void UEchobeatsGamingIntegration::UpdateTriadState(int32 TriadIndex)
{
    if (!TriadStates.IsValidIndex(TriadIndex))
    {
        return;
    }

    FEchobeatsTriadState& Triad = TriadStates[TriadIndex];

    // Calculate synchronization quality
    float SyncQuality = GetStreamSynchronizationQuality();
    Triad.SynchronizationQuality = SyncQuality;

    // Calculate cross-stream coherence
    Triad.CrossStreamCoherence = CalculateCrossStreamCoherence();
}

void UEchobeatsGamingIntegration::ApplySalienceDecay(float DeltaTime)
{
    TArray<FString> ToRemove;
    TArray<FString> AllKeys;
    
    for (const auto& Pair : SalienceMap.ElementSalience)
    {
        AllKeys.Add(Pair.Key);
    }
    
    for (const FString& Key : AllKeys)
    {
        SalienceMap.ElementSalience[Key] -= SalienceDecayRate * DeltaTime;
        if (SalienceMap.ElementSalience[Key] <= 0.0f)
        {
            ToRemove.Add(Key);
        }
    }

    for (const FString& Key : ToRemove)
    {
        SalienceMap.ElementSalience.Remove(Key);
    }
}

float UEchobeatsGamingIntegration::CalculateFeatureSimilarity(const TArray<float>& Features1, const TArray<float>& Features2) const
{
    if (Features1.Num() != Features2.Num() || Features1.Num() == 0)
    {
        return 0.0f;
    }

    // Cosine similarity
    float DotProduct = 0.0f;
    float Norm1 = 0.0f;
    float Norm2 = 0.0f;

    for (int32 i = 0; i < Features1.Num(); i++)
    {
        DotProduct += Features1[i] * Features2[i];
        Norm1 += Features1[i] * Features1[i];
        Norm2 += Features2[i] * Features2[i];
    }

    if (Norm1 == 0.0f || Norm2 == 0.0f)
    {
        return 0.0f;
    }

    return DotProduct / (FMath::Sqrt(Norm1) * FMath::Sqrt(Norm2));
}

void UEchobeatsGamingIntegration::UpdatePredictionModel(const TArray<float>& State, const TArray<float>& NextState, const FString& Action)
{
    // Update prediction model based on observed transition
    // This would be more sophisticated in full implementation

    // Calculate prediction error for this transition
    TArray<float> Predicted = PredictOutcome(Action, State);
    IntegrateFeedback(Predicted, NextState);
}
