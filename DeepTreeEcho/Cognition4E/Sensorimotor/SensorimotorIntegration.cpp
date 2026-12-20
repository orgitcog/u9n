/**
 * Sensorimotor Integration Implementation
 * 
 * Implements the sensorimotor coupling layer for Deep-Tree-Echo avatar control.
 */

#include "SensorimotorIntegration.h"
#include "../../ActiveInference/AXIOMActiveInference.h"
#include "Core/CognitiveCycleManager.h"
#include "Wisdom/WisdomCultivation.h"
#include "Math/UnrealMathUtility.h"

// ========================================
// CONSTRUCTOR
// ========================================

USensorimotorIntegration::USensorimotorIntegration()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.0f;
}

// ========================================
// LIFECYCLE
// ========================================

void USensorimotorIntegration::BeginPlay()
{
    Super::BeginPlay();
    Initialize();
}

void USensorimotorIntegration::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    
    AccumulatedTime += DeltaTime;
    
    // Process sensory prediction
    if (Config.bEnablePredictiveControl)
    {
        ProcessSensoryPrediction();
        ProcessMotorPrediction();
    }
    
    // Update attention based on prediction errors
    UpdateAttention();
    
    // Detect affordances
    if (Config.bEnableAffordanceDetection)
    {
        DetectAffordances();
    }
    
    // Adapt body schema if needed
    if (Config.bEnableBodySchemaAdaptation)
    {
        AdaptBodySchema();
    }
    
    // Integrate with cognitive cycle
    if (CognitiveCycleManager)
    {
        int32 GlobalStep = CognitiveCycleManager->GetCycleState().GlobalStep;
        if (GlobalStep != LastProcessedStep)
        {
            EConsciousnessStream ActiveStream;
            int32 StepInCycle = ((GlobalStep - 1) % 12) + 1;
            
            if (StepInCycle >= 1 && StepInCycle <= 4)
                ActiveStream = EConsciousnessStream::Perception;
            else if (StepInCycle >= 5 && StepInCycle <= 8)
                ActiveStream = EConsciousnessStream::Action;
            else
                ActiveStream = EConsciousnessStream::Simulation;
            
            ProcessCognitiveStep(GlobalStep, ActiveStream);
            LastProcessedStep = GlobalStep;
        }
    }
    
    // Periodically consolidate contingencies
    if (FMath::Fmod(AccumulatedTime, 10.0f) < DeltaTime)
    {
        ConsolidateContingencies();
    }
}

// ========================================
// INITIALIZATION
// ========================================

void USensorimotorIntegration::Initialize()
{
    // Initialize body schema with default values
    CurrentState.BodySchema.State = EBodySchemaState::Calibrating;
    CurrentState.BodySchema.ReachableSpace = FBox(FVector(-100, -100, 0), FVector(100, 100, 200));
    
    // Set default effector capabilities
    CurrentState.BodySchema.EffectorCapabilities.Add(EMotorEffector::Locomotion, 1.0f);
    CurrentState.BodySchema.EffectorCapabilities.Add(EMotorEffector::Manipulation, 1.0f);
    CurrentState.BodySchema.EffectorCapabilities.Add(EMotorEffector::Gaze, 1.0f);
    CurrentState.BodySchema.EffectorCapabilities.Add(EMotorEffector::Vocalization, 1.0f);
    CurrentState.BodySchema.EffectorCapabilities.Add(EMotorEffector::Expression, 1.0f);
    CurrentState.BodySchema.EffectorCapabilities.Add(EMotorEffector::Posture, 1.0f);
    
    // Initialize coupling mode
    CurrentState.CouplingMode = ECouplingMode::Reactive;
    
    UE_LOG(LogTemp, Log, TEXT("Sensorimotor Integration initialized"));
}

void USensorimotorIntegration::Reset()
{
    CurrentState = FSensorimotorState();
    PreviousState = FSensorimotorState();
    Contingencies.Empty();
    PredictedSensory.Empty();
    PredictedMotor.Empty();
    AccumulatedTime = 0.0f;
    
    Initialize();
}

// ========================================
// SENSORY INPUT
// ========================================

void USensorimotorIntegration::RegisterSensoryChannel(FName ChannelID, ESensoryModality Modality, int32 DataDimension)
{
    FSensoryChannel NewChannel;
    NewChannel.ChannelID = ChannelID;
    NewChannel.Modality = Modality;
    NewChannel.RawData.SetNum(DataDimension);
    NewChannel.Features.SetNum(DataDimension);
    NewChannel.AttentionWeight = 1.0f;
    NewChannel.Reliability = 1.0f;
    
    CurrentState.SensoryChannels.Add(NewChannel);
    
    UE_LOG(LogTemp, Log, TEXT("Registered sensory channel: %s"), *ChannelID.ToString());
}

void USensorimotorIntegration::UpdateSensoryChannel(FName ChannelID, const TArray<float>& RawData)
{
    for (FSensoryChannel& Channel : CurrentState.SensoryChannels)
    {
        if (Channel.ChannelID == ChannelID)
        {
            // Store previous for prediction error
            TArray<float> PreviousData = Channel.RawData;
            
            // Update raw data
            Channel.RawData = RawData;
            Channel.LastUpdateTime = AccumulatedTime;
            
            // Extract features (simple normalization for now)
            Channel.Features = NormalizeFeatures(RawData);
            
            // Compute prediction error if we have a prediction
            if (PredictedSensory.Contains(ChannelID))
            {
                const TArray<float>& Predicted = PredictedSensory[ChannelID];
                float Error = 0.0f;
                for (int32 i = 0; i < FMath::Min(RawData.Num(), Predicted.Num()); ++i)
                {
                    Error += FMath::Square(RawData[i] - Predicted[i]);
                }
                Channel.PredictionError = FMath::Sqrt(Error / FMath::Max(1, RawData.Num()));
                
                // Broadcast if error exceeds threshold
                if (Channel.PredictionError > Config.AdaptationThreshold)
                {
                    OnPredictionError.Broadcast(ChannelID, Channel.PredictionError);
                }
            }
            
            break;
        }
    }
}

void USensorimotorIntegration::SetChannelAttention(FName ChannelID, float AttentionWeight)
{
    for (FSensoryChannel& Channel : CurrentState.SensoryChannels)
    {
        if (Channel.ChannelID == ChannelID)
        {
            Channel.AttentionWeight = FMath::Clamp(AttentionWeight, 0.0f, 1.0f);
            break;
        }
    }
}

TArray<float> USensorimotorIntegration::GetIntegratedSensoryFeatures() const
{
    TArray<float> Integrated;
    float TotalWeight = 0.0f;
    
    // Weighted combination of all sensory features
    for (const FSensoryChannel& Channel : CurrentState.SensoryChannels)
    {
        float Weight = Channel.AttentionWeight * Channel.Reliability;
        TotalWeight += Weight;
        
        if (Integrated.Num() == 0)
        {
            Integrated.SetNum(Channel.Features.Num());
            for (int32 i = 0; i < Integrated.Num(); ++i)
                Integrated[i] = 0.0f;
        }
        
        for (int32 i = 0; i < FMath::Min(Integrated.Num(), Channel.Features.Num()); ++i)
        {
            Integrated[i] += Weight * Channel.Features[i];
        }
    }
    
    // Normalize by total weight
    if (TotalWeight > 0.0f)
    {
        for (float& Val : Integrated)
        {
            Val /= TotalWeight;
        }
    }
    
    return Integrated;
}

float USensorimotorIntegration::ComputeSensoryPredictionError(FName ChannelID) const
{
    for (const FSensoryChannel& Channel : CurrentState.SensoryChannels)
    {
        if (Channel.ChannelID == ChannelID)
        {
            return Channel.PredictionError;
        }
    }
    return 0.0f;
}

// ========================================
// MOTOR OUTPUT
// ========================================

void USensorimotorIntegration::RegisterMotorChannel(FName ChannelID, EMotorEffector Effector, int32 CommandDimension)
{
    FMotorChannel NewChannel;
    NewChannel.ChannelID = ChannelID;
    NewChannel.Effector = Effector;
    NewChannel.TargetCommand.SetNum(CommandDimension);
    NewChannel.CurrentState.SetNum(CommandDimension);
    NewChannel.CommandGain = 1.0f;
    NewChannel.Confidence = 1.0f;
    
    CurrentState.MotorChannels.Add(NewChannel);
    
    UE_LOG(LogTemp, Log, TEXT("Registered motor channel: %s"), *ChannelID.ToString());
}

void USensorimotorIntegration::SetMotorCommand(FName ChannelID, const TArray<float>& Command, float Gain)
{
    for (FMotorChannel& Channel : CurrentState.MotorChannels)
    {
        if (Channel.ChannelID == ChannelID)
        {
            Channel.TargetCommand = Command;
            Channel.CommandGain = FMath::Clamp(Gain, 0.0f, 1.0f);
            Channel.bIsExecuting = true;
            Channel.Progress = 0.0f;
            break;
        }
    }
}

void USensorimotorIntegration::UpdateMotorFeedback(FName ChannelID, const TArray<float>& CurrentStateData)
{
    for (FMotorChannel& Channel : CurrentState.MotorChannels)
    {
        if (Channel.ChannelID == ChannelID)
        {
            Channel.CurrentState = CurrentStateData;
            
            // Update progress based on distance to target
            if (Channel.bIsExecuting && Channel.TargetCommand.Num() > 0)
            {
                float Distance = 0.0f;
                float MaxDist = 0.0f;
                for (int32 i = 0; i < FMath::Min(CurrentStateData.Num(), Channel.TargetCommand.Num()); ++i)
                {
                    Distance += FMath::Abs(Channel.TargetCommand[i] - CurrentStateData[i]);
                    MaxDist += FMath::Abs(Channel.TargetCommand[i]);
                }
                
                if (MaxDist > 0.0f)
                {
                    Channel.Progress = 1.0f - FMath::Clamp(Distance / MaxDist, 0.0f, 1.0f);
                }
                
                // Check if execution complete
                if (Channel.Progress > 0.95f)
                {
                    Channel.bIsExecuting = false;
                    Channel.Progress = 1.0f;
                }
            }
            break;
        }
    }
}

TMap<FName, TArray<float>> USensorimotorIntegration::GetAllMotorCommands() const
{
    TMap<FName, TArray<float>> Commands;
    for (const FMotorChannel& Channel : CurrentState.MotorChannels)
    {
        if (Channel.bIsExecuting)
        {
            TArray<float> ScaledCommand;
            ScaledCommand.SetNum(Channel.TargetCommand.Num());
            for (int32 i = 0; i < Channel.TargetCommand.Num(); ++i)
            {
                ScaledCommand[i] = Channel.TargetCommand[i] * Channel.CommandGain;
            }
            Commands.Add(Channel.ChannelID, ScaledCommand);
        }
    }
    return Commands;
}

void USensorimotorIntegration::ExecuteWithPrediction(FName ChannelID)
{
    for (FMotorChannel& Channel : CurrentState.MotorChannels)
    {
        if (Channel.ChannelID == ChannelID)
        {
            // Predict sensory consequences
            TArray<float> PredictedConsequence = PredictSensoryConsequence(Channel.TargetCommand);
            
            // Store prediction for later verification
            PredictedMotor.Add(ChannelID, PredictedConsequence);
            
            // Execute command
            Channel.bIsExecuting = true;
            Channel.Progress = 0.0f;
            
            break;
        }
    }
}

// ========================================
// CONTINGENCY LEARNING
// ========================================

int32 USensorimotorIntegration::LearnContingency(const TArray<float>& ActionPattern, const TArray<float>& SensoryChange)
{
    // Check if similar contingency exists
    int32 ExistingID = FindMatchingContingency(ActionPattern);
    if (ExistingID >= 0)
    {
        // Update existing contingency
        FSensorimotorContingency& Existing = Contingencies[ExistingID];
        
        // Blend sensory change with existing
        float Alpha = Config.ContingencyLearningRate;
        for (int32 i = 0; i < FMath::Min(Existing.ExpectedSensoryChange.Num(), SensoryChange.Num()); ++i)
        {
            Existing.ExpectedSensoryChange[i] = (1.0f - Alpha) * Existing.ExpectedSensoryChange[i] + Alpha * SensoryChange[i];
        }
        
        Existing.ActivationCount++;
        Existing.LastActivationTime = AccumulatedTime;
        
        return ExistingID;
    }
    
    // Create new contingency
    if (Contingencies.Num() >= Config.MaxContingencies)
    {
        // Remove least reliable contingency
        int32 WeakestIdx = 0;
        float WeakestReliability = FLT_MAX;
        for (int32 i = 0; i < Contingencies.Num(); ++i)
        {
            if (Contingencies[i].Reliability < WeakestReliability)
            {
                WeakestReliability = Contingencies[i].Reliability;
                WeakestIdx = i;
            }
        }
        Contingencies.RemoveAt(WeakestIdx);
    }
    
    FSensorimotorContingency NewContingency;
    NewContingency.ContingencyID = Contingencies.Num();
    NewContingency.ActionPattern = ActionPattern;
    NewContingency.ExpectedSensoryChange = SensoryChange;
    NewContingency.Reliability = 0.5f;
    NewContingency.ActivationCount = 1;
    NewContingency.LastActivationTime = AccumulatedTime;
    
    Contingencies.Add(NewContingency);
    
    OnContingencyLearned.Broadcast(NewContingency.ContingencyID);
    
    return NewContingency.ContingencyID;
}

void USensorimotorIntegration::UpdateContingencyReliability(int32 ContingencyID, bool bSuccessful)
{
    if (ContingencyID >= 0 && ContingencyID < Contingencies.Num())
    {
        FSensorimotorContingency& Contingency = Contingencies[ContingencyID];
        
        float Delta = bSuccessful ? 0.1f : -0.1f;
        Contingency.Reliability = FMath::Clamp(Contingency.Reliability + Delta, 0.0f, 1.0f);
    }
}

TArray<float> USensorimotorIntegration::PredictSensoryConsequence(const TArray<float>& ActionPattern) const
{
    TArray<float> Prediction;
    float TotalWeight = 0.0f;
    
    // Weighted combination of matching contingencies
    for (const FSensorimotorContingency& Contingency : Contingencies)
    {
        float Similarity = ComputeFeatureSimilarity(ActionPattern, Contingency.ActionPattern);
        if (Similarity > 0.5f)
        {
            float Weight = Similarity * Contingency.Reliability;
            TotalWeight += Weight;
            
            if (Prediction.Num() == 0)
            {
                Prediction.SetNum(Contingency.ExpectedSensoryChange.Num());
                for (float& Val : Prediction) Val = 0.0f;
            }
            
            for (int32 i = 0; i < FMath::Min(Prediction.Num(), Contingency.ExpectedSensoryChange.Num()); ++i)
            {
                Prediction[i] += Weight * Contingency.ExpectedSensoryChange[i];
            }
        }
    }
    
    if (TotalWeight > 0.0f)
    {
        for (float& Val : Prediction)
        {
            Val /= TotalWeight;
        }
    }
    
    return Prediction;
}

int32 USensorimotorIntegration::FindMatchingContingency(const TArray<float>& ActionPattern) const
{
    int32 BestMatch = -1;
    float BestSimilarity = 0.8f; // Threshold for matching
    
    for (int32 i = 0; i < Contingencies.Num(); ++i)
    {
        float Similarity = ComputeFeatureSimilarity(ActionPattern, Contingencies[i].ActionPattern);
        if (Similarity > BestSimilarity)
        {
            BestSimilarity = Similarity;
            BestMatch = i;
        }
    }
    
    return BestMatch;
}

// ========================================
// AFFORDANCE DETECTION
// ========================================

void USensorimotorIntegration::DetectAffordances()
{
    CurrentState.Affordances.Empty();
    
    // Get integrated sensory features
    TArray<float> Features = GetIntegratedSensoryFeatures();
    if (Features.Num() == 0) return;
    
    // Check each contingency for potential affordance
    for (const FSensorimotorContingency& Contingency : Contingencies)
    {
        if (Contingency.Reliability < 0.3f) continue;
        
        // Check if current sensory state affords this action
        // (simplified: check if expected sensory change would be beneficial)
        float Utility = 0.0f;
        for (float Change : Contingency.ExpectedSensoryChange)
        {
            Utility += Change; // Positive changes are beneficial
        }
        
        if (Utility > 0.0f)
        {
            FAffordance NewAffordance;
            NewAffordance.AffordanceID = CurrentState.Affordances.Num();
            NewAffordance.ActionType = FName(*FString::Printf(TEXT("Action_%d"), Contingency.ContingencyID));
            NewAffordance.Strength = Contingency.Reliability * (Utility / Contingency.ExpectedSensoryChange.Num());
            NewAffordance.ExpectedUtility = Utility;
            NewAffordance.bIsReachable = true;
            
            CurrentState.Affordances.Add(NewAffordance);
            
            OnAffordanceDetected.Broadcast(NewAffordance.ActionType, NewAffordance.Strength);
        }
    }
    
    // Sort by strength
    CurrentState.Affordances.Sort([](const FAffordance& A, const FAffordance& B) {
        return A.Strength > B.Strength;
    });
}

TArray<FAffordance> USensorimotorIntegration::GetAffordancesForAction(FName ActionType) const
{
    TArray<FAffordance> Matching;
    for (const FAffordance& Aff : CurrentState.Affordances)
    {
        if (Aff.ActionType == ActionType)
        {
            Matching.Add(Aff);
        }
    }
    return Matching;
}

FAffordance USensorimotorIntegration::GetStrongestAffordance() const
{
    if (CurrentState.Affordances.Num() > 0)
    {
        return CurrentState.Affordances[0];
    }
    return FAffordance();
}

bool USensorimotorIntegration::IsActionAfforded(FName ActionType) const
{
    for (const FAffordance& Aff : CurrentState.Affordances)
    {
        if (Aff.ActionType == ActionType && Aff.Strength > 0.3f)
        {
            return true;
        }
    }
    return false;
}

// ========================================
// BODY SCHEMA
// ========================================

void USensorimotorIntegration::UpdateBodyPartPosition(FName PartName, FVector Position, FRotator Orientation)
{
    CurrentState.BodySchema.PartPositions.Add(PartName, Position);
    CurrentState.BodySchema.PartOrientations.Add(PartName, Orientation);
    
    // Update reachable space based on part positions
    if (CurrentState.BodySchema.PartPositions.Num() > 0)
    {
        FVector Min(FLT_MAX, FLT_MAX, FLT_MAX);
        FVector Max(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        
        for (const auto& Pair : CurrentState.BodySchema.PartPositions)
        {
            Min = Min.ComponentMin(Pair.Value - FVector(50, 50, 50));
            Max = Max.ComponentMax(Pair.Value + FVector(50, 50, 50));
        }
        
        CurrentState.BodySchema.ReachableSpace = FBox(Min, Max);
    }
}

void USensorimotorIntegration::ExtendBodySchema(FName ToolName, FVector Extension)
{
    CurrentState.BodySchema.CurrentTool = ToolName;
    CurrentState.BodySchema.ToolExtension = Extension;
    CurrentState.BodySchema.State = EBodySchemaState::Extended;
    
    // Expand reachable space
    CurrentState.BodySchema.ReachableSpace = CurrentState.BodySchema.ReachableSpace.ExpandBy(Extension.Size());
    
    OnBodySchemaAdapted.Broadcast(EBodySchemaState::Extended);
}

void USensorimotorIntegration::ResetBodySchema()
{
    CurrentState.BodySchema.CurrentTool = NAME_None;
    CurrentState.BodySchema.ToolExtension = FVector::ZeroVector;
    CurrentState.BodySchema.State = EBodySchemaState::Normal;
    
    OnBodySchemaAdapted.Broadcast(EBodySchemaState::Normal);
}

bool USensorimotorIntegration::IsPositionReachable(FVector Position) const
{
    return CurrentState.BodySchema.ReachableSpace.IsInside(Position);
}

float USensorimotorIntegration::GetEffectorCapability(EMotorEffector Effector) const
{
    if (const float* Capability = CurrentState.BodySchema.EffectorCapabilities.Find(Effector))
    {
        return *Capability;
    }
    return 0.0f;
}

// ========================================
// COGNITIVE CYCLE INTEGRATION
// ========================================

void USensorimotorIntegration::ProcessCognitiveStep(int32 GlobalStep, EConsciousnessStream ActiveStream)
{
    int32 StepInCycle = ((GlobalStep - 1) % 12) + 1;
    
    switch (ActiveStream)
    {
    case EConsciousnessStream::Perception:
        // Steps 1-4: Sensory processing
        if (StepInCycle == 1)
        {
            // Compute salience map
            TArray<float> Salience = GetSalienceMap();
            
            // Update attention based on salience
            for (int32 i = 0; i < CurrentState.SensoryChannels.Num(); ++i)
            {
                if (i < Salience.Num())
                {
                    CurrentState.SensoryChannels[i].AttentionWeight = 
                        0.7f * CurrentState.SensoryChannels[i].AttentionWeight + 0.3f * Salience[i];
                }
            }
        }
        else if (StepInCycle == 4)
        {
            // Integrate sensory features
            TArray<float> Integrated = GetIntegratedSensoryFeatures();
            
            // Feed to AXIOM if available
            if (AXIOMComponent)
            {
                // AXIOM will process this in its perception step
            }
        }
        break;
        
    case EConsciousnessStream::Action:
        // Steps 5-8: Motor processing
        if (StepInCycle == 5)
        {
            // Check action readiness
            float Readiness = GetActionReadiness();
            
            // Update coupling mode based on readiness
            if (Readiness > 0.8f)
            {
                CurrentState.CouplingMode = ECouplingMode::Habitual;
            }
            else if (Readiness > 0.5f)
            {
                CurrentState.CouplingMode = ECouplingMode::Predictive;
            }
            else
            {
                CurrentState.CouplingMode = ECouplingMode::Reactive;
            }
        }
        else if (StepInCycle == 8)
        {
            // Execute motor commands with prediction
            for (FMotorChannel& Channel : CurrentState.MotorChannels)
            {
                if (Channel.bIsExecuting)
                {
                    ExecuteWithPrediction(Channel.ChannelID);
                }
            }
        }
        break;
        
    case EConsciousnessStream::Simulation:
        // Steps 9-12: Prediction and learning
        if (StepInCycle == 9)
        {
            // Process sensory predictions
            ProcessSensoryPrediction();
        }
        else if (StepInCycle == 12)
        {
            // Learn from prediction errors
            for (const FSensoryChannel& Channel : CurrentState.SensoryChannels)
            {
                if (Channel.PredictionError > Config.AdaptationThreshold)
                {
                    // Trigger contingency learning
                    // (actual learning happens when motor command completes)
                }
            }
        }
        break;
    }
}

TArray<float> USensorimotorIntegration::GetSalienceMap() const
{
    TArray<float> Salience;
    Salience.SetNum(CurrentState.SensoryChannels.Num());
    
    for (int32 i = 0; i < CurrentState.SensoryChannels.Num(); ++i)
    {
        const FSensoryChannel& Channel = CurrentState.SensoryChannels[i];
        
        // Salience based on prediction error and reliability
        float ErrorSalience = Channel.PredictionError;
        float ReliabilitySalience = 1.0f - Channel.Reliability;
        
        // Combine factors
        Salience[i] = 0.7f * ErrorSalience + 0.3f * ReliabilitySalience;
        Salience[i] = FMath::Clamp(Salience[i], 0.0f, 1.0f);
    }
    
    return Salience;
}

float USensorimotorIntegration::GetActionReadiness() const
{
    float Readiness = 0.0f;
    int32 Count = 0;
    
    for (const FMotorChannel& Channel : CurrentState.MotorChannels)
    {
        // Readiness based on confidence and capability
        float EffectorCap = GetEffectorCapability(Channel.Effector);
        Readiness += Channel.Confidence * EffectorCap;
        Count++;
    }
    
    if (Count > 0)
    {
        Readiness /= Count;
    }
    
    // Also factor in overall coherence
    Readiness *= CurrentState.Coherence;
    
    return FMath::Clamp(Readiness, 0.0f, 1.0f);
}

// ========================================
// INTERNAL METHODS
// ========================================

void USensorimotorIntegration::ProcessSensoryPrediction()
{
    // Generate predictions for next sensory state based on current motor commands
    for (const FMotorChannel& Channel : CurrentState.MotorChannels)
    {
        if (Channel.bIsExecuting)
        {
            TArray<float> Predicted = PredictSensoryConsequence(Channel.TargetCommand);
            if (Predicted.Num() > 0)
            {
                // Store prediction for verification
                PredictedSensory.Add(Channel.ChannelID, Predicted);
            }
        }
    }
}

void USensorimotorIntegration::ProcessMotorPrediction()
{
    // Predict motor state evolution
    for (FMotorChannel& Channel : CurrentState.MotorChannels)
    {
        if (Channel.bIsExecuting)
        {
            // Simple linear prediction toward target
            TArray<float> Predicted;
            Predicted.SetNum(Channel.CurrentState.Num());
            
            float Alpha = 0.1f; // Prediction step
            for (int32 i = 0; i < Channel.CurrentState.Num(); ++i)
            {
                Predicted[i] = Channel.CurrentState[i] + Alpha * (Channel.TargetCommand[i] - Channel.CurrentState[i]);
            }
            
            PredictedMotor.Add(Channel.ChannelID, Predicted);
        }
    }
}

void USensorimotorIntegration::UpdateAttention()
{
    // Decay attention over time
    for (FSensoryChannel& Channel : CurrentState.SensoryChannels)
    {
        // Increase attention for channels with high prediction error
        if (Channel.PredictionError > Config.AdaptationThreshold)
        {
            Channel.AttentionWeight = FMath::Min(1.0f, Channel.AttentionWeight + 0.1f);
        }
        else
        {
            // Decay toward baseline
            Channel.AttentionWeight = FMath::Max(0.1f, Channel.AttentionWeight - Config.AttentionDecay * 0.01f);
        }
    }
}

void USensorimotorIntegration::ConsolidateContingencies()
{
    // Merge similar contingencies
    for (int32 i = 0; i < Contingencies.Num(); ++i)
    {
        for (int32 j = i + 1; j < Contingencies.Num(); ++j)
        {
            float Similarity = ComputeFeatureSimilarity(Contingencies[i].ActionPattern, Contingencies[j].ActionPattern);
            if (Similarity > 0.9f)
            {
                // Merge j into i
                float Wi = Contingencies[i].ActivationCount;
                float Wj = Contingencies[j].ActivationCount;
                float Total = Wi + Wj;
                
                for (int32 k = 0; k < Contingencies[i].ExpectedSensoryChange.Num(); ++k)
                {
                    Contingencies[i].ExpectedSensoryChange[k] = 
                        (Wi * Contingencies[i].ExpectedSensoryChange[k] + Wj * Contingencies[j].ExpectedSensoryChange[k]) / Total;
                }
                
                Contingencies[i].Reliability = (Wi * Contingencies[i].Reliability + Wj * Contingencies[j].Reliability) / Total;
                Contingencies[i].ActivationCount = Total;
                
                Contingencies.RemoveAt(j);
                j--;
            }
        }
    }
    
    // Prune weak contingencies
    Contingencies.RemoveAll([](const FSensorimotorContingency& C) {
        return C.Reliability < 0.1f && C.ActivationCount < 5;
    });
}

void USensorimotorIntegration::AdaptBodySchema()
{
    // Compute overall prediction error
    float TotalError = 0.0f;
    int32 Count = 0;
    
    for (const FSensoryChannel& Channel : CurrentState.SensoryChannels)
    {
        if (Channel.Modality == ESensoryModality::Proprioceptive)
        {
            TotalError += Channel.PredictionError;
            Count++;
        }
    }
    
    if (Count > 0)
    {
        TotalError /= Count;
    }
    
    // Adapt body schema state based on error
    if (TotalError > Config.AdaptationThreshold)
    {
        if (CurrentState.BodySchema.State != EBodySchemaState::Adapting)
        {
            CurrentState.BodySchema.State = EBodySchemaState::Adapting;
            OnBodySchemaAdapted.Broadcast(EBodySchemaState::Adapting);
        }
    }
    else if (CurrentState.BodySchema.State == EBodySchemaState::Adapting)
    {
        CurrentState.BodySchema.State = EBodySchemaState::Normal;
        OnBodySchemaAdapted.Broadcast(EBodySchemaState::Normal);
    }
    
    // Update coherence
    CurrentState.Coherence = 1.0f - FMath::Clamp(TotalError, 0.0f, 1.0f);
}

float USensorimotorIntegration::ComputeFeatureSimilarity(const TArray<float>& A, const TArray<float>& B) const
{
    if (A.Num() == 0 || B.Num() == 0) return 0.0f;
    
    float DotProduct = 0.0f;
    float NormA = 0.0f;
    float NormB = 0.0f;
    
    int32 MinLen = FMath::Min(A.Num(), B.Num());
    for (int32 i = 0; i < MinLen; ++i)
    {
        DotProduct += A[i] * B[i];
        NormA += A[i] * A[i];
        NormB += B[i] * B[i];
    }
    
    float Denom = FMath::Sqrt(NormA) * FMath::Sqrt(NormB);
    if (Denom < 0.0001f) return 0.0f;
    
    return FMath::Clamp(DotProduct / Denom, 0.0f, 1.0f);
}

TArray<float> USensorimotorIntegration::NormalizeFeatures(const TArray<float>& Features) const
{
    TArray<float> Normalized = Features;
    
    float Sum = 0.0f;
    for (float Val : Features)
    {
        Sum += Val * Val;
    }
    
    float Norm = FMath::Sqrt(Sum);
    if (Norm > 0.0001f)
    {
        for (float& Val : Normalized)
        {
            Val /= Norm;
        }
    }
    
    return Normalized;
}

// ============================================================================
// Methods restored from Embodied/SensorimotorIntegration_legacy.cpp: the header
// declares them and this file did not define them.
// ============================================================================

void USensorimotorIntegration::FindComponentReferences()
{
    AActor* Owner = GetOwner();
    if (Owner)
    {
        CognitiveCycleManager = Owner->FindComponentByClass<UCognitiveCycleManager>();
        WisdomComponent = Owner->FindComponentByClass<UWisdomCultivation>();
    }
}

void USensorimotorIntegration::RegisterSensoryInput(const FSensoryInput& Input)
{
    FSensoryInput NewInput = Input;
    NewInput.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

    CurrentInputs.Add(NewInput);
    OnSensoryInput.Broadcast(NewInput);

    // Update wisdom component salience if available
    if (WisdomComponent && Input.Salience > 0.5f)
    {
        WisdomComponent->AddSalienceItem(Input.InputID, Input.Salience, Input.Intensity);
    }
}

TArray<FSensoryInput> USensorimotorIntegration::GetCurrentSensoryInputs() const
{
    return CurrentInputs;
}

TArray<FSensoryInput> USensorimotorIntegration::GetInputsByModality(ESensoryModality Modality) const
{
    TArray<FSensoryInput> FilteredInputs;
    for (const FSensoryInput& Input : CurrentInputs)
    {
        if (Input.Modality == Modality)
        {
            FilteredInputs.Add(Input);
        }
    }
    return FilteredInputs;
}

FSensoryInput USensorimotorIntegration::GetMostSalientInput() const
{
    FSensoryInput MostSalient;
    float HighestSalience = -1.0f;

    for (const FSensoryInput& Input : CurrentInputs)
    {
        if (Input.Salience > HighestSalience)
        {
            HighestSalience = Input.Salience;
            MostSalient = Input;
        }
    }

    return MostSalient;
}

void USensorimotorIntegration::ClearOldInputs(float MaxAge)
{
    float CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

    CurrentInputs.RemoveAll([CurrentTime, MaxAge](const FSensoryInput& Input) {
        return (CurrentTime - Input.Timestamp) > MaxAge;
    });
}

void USensorimotorIntegration::IssueMotorCommand(const FMotorCommand& Command)
{
    // Add to pending commands sorted by priority
    int32 InsertIndex = 0;
    for (int32 i = 0; i < PendingCommands.Num(); ++i)
    {
        if (Command.Priority > PendingCommands[i].Priority)
        {
            InsertIndex = i;
            break;
        }
        InsertIndex = i + 1;
    }

    PendingCommands.Insert(Command, InsertIndex);
    OnMotorCommand.Broadcast(Command);

    // Register affordance selection if available
    if (WisdomComponent)
    {
        WisdomComponent->AddAffordance(Command.CommandID, 
            UEnum::GetValueAsString(Command.ActionType), 1.0f, Command.Priority);
    }
}

TArray<FMotorCommand> USensorimotorIntegration::GetPendingCommands() const
{
    return PendingCommands;
}

void USensorimotorIntegration::CancelCommand(const FString& CommandID)
{
    PendingCommands.RemoveAll([&CommandID](const FMotorCommand& Cmd) {
        return Cmd.CommandID == CommandID;
    });
}

void USensorimotorIntegration::CancelAllCommands()
{
    PendingCommands.Empty();
    CurrentCommand = FMotorCommand();
}

FMotorCommand USensorimotorIntegration::GetCurrentCommand() const
{
    return CurrentCommand;
}

FDetectedAffordance USensorimotorIntegration::GetBestAffordance() const
{
    FDetectedAffordance Best;
    float HighestScore = -1.0f;

    for (const FDetectedAffordance& Aff : DetectedAffordancesLegacy)
    {
        float Score = Aff.Availability * 0.3f +
                      Aff.SkillMatch * 0.2f +
                      Aff.ContextualRelevance * 0.2f +
                      Aff.ExpectedUtility * 0.2f -
                      Aff.Risk * 0.1f;

        if (Score > HighestScore)
        {
            HighestScore = Score;
            Best = Aff;
        }
    }

    return Best;
}

void USensorimotorIntegration::SelectAffordance(const FString& AffordanceID)
{
    SelectedAffordanceID = AffordanceID;

    // Find the affordance and generate motor commands
    for (const FDetectedAffordance& Aff : DetectedAffordancesLegacy)
    {
        if (Aff.AffordanceID == AffordanceID)
        {
            // Generate appropriate motor command
            FMotorCommand Command;
            Command.CommandID = FString::Printf(TEXT("CMD_%s"), *AffordanceID);
            Command.TargetLocation = Aff.Location;
            Command.Priority = Aff.ExpectedUtility;

            if (Aff.ActionVerb == TEXT("grasp"))
            {
                Command.ActionType = EMotorActionType::Manipulation;
                Command.Intensity = 0.8f;
            }
            else if (Aff.ActionVerb == TEXT("reach"))
            {
                Command.ActionType = EMotorActionType::Manipulation;
                Command.Intensity = 0.5f;
            }
            else
            {
                Command.ActionType = EMotorActionType::Locomotion;
                Command.Intensity = 0.6f;
            }

            IssueMotorCommand(Command);

            // Update wisdom component
            if (WisdomComponent)
            {
                WisdomComponent->SelectAffordance(AffordanceID);
            }

            break;
        }
    }
}

TArray<FDetectedAffordance> USensorimotorIntegration::GetDetectedAffordances() const
{
    return DetectedAffordancesLegacy;
}

void USensorimotorIntegration::UpdateBodySchema()
{
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    // Update position and orientation
    FVector NewPosition = Owner->GetActorLocation();
    FRotator NewOrientation = Owner->GetActorRotation();

    // Calculate velocity
    float DeltaTime = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
    if (DeltaTime > 0.0f)
    {
        EmbodimentState.BodySchema.Velocity = (NewPosition - EmbodimentState.BodySchema.Position) / DeltaTime;
    }

    EmbodimentState.BodySchema.Position = NewPosition;
    EmbodimentState.BodySchema.Orientation = NewOrientation;

    // Update stability based on velocity
    float Speed = EmbodimentState.BodySchema.Velocity.Size();
    EmbodimentState.BodySchema.Stability = FMath::Clamp(1.0f - Speed * 0.001f, 0.0f, 1.0f);
}

FSensorimotorBodySchema USensorimotorIntegration::GetBodySchema() const
{
    return EmbodimentState.BodySchema;
}

void USensorimotorIntegration::SetLimbTransform(const FString& LimbName, const FTransform& Transform)
{
    EmbodimentState.BodySchema.LimbTransforms.Add(LimbName, Transform);
}

FTransform USensorimotorIntegration::GetLimbTransform(const FString& LimbName) const
{
    if (EmbodimentState.BodySchema.LimbTransforms.Contains(LimbName))
    {
        return EmbodimentState.BodySchema.LimbTransforms[LimbName];
    }
    return FTransform::Identity;
}

void USensorimotorIntegration::UpdatePeripersonalSpace()
{
    EmbodimentState.PeripersonalSpace.ObjectsInReach.Empty();

    FVector CurrentPosition = EmbodimentState.BodySchema.Position;

    for (const FSensoryInput& Input : CurrentInputs)
    {
        float Distance = FVector::Dist(CurrentPosition, Input.SpatialLocation);
        if (Distance <= EmbodimentState.PeripersonalSpace.ReachRadius)
        {
            EmbodimentState.PeripersonalSpace.ObjectsInReach.Add(Input.InputID);
        }
    }

    // Update crowdedness
    EmbodimentState.PeripersonalSpace.Crowdedness = 
        FMath::Min(1.0f, EmbodimentState.PeripersonalSpace.ObjectsInReach.Num() * 0.1f);
}

FPeripersonalSpace USensorimotorIntegration::GetPeripersonalSpace() const
{
    return EmbodimentState.PeripersonalSpace;
}

bool USensorimotorIntegration::IsObjectInReach(const FString& ObjectID) const
{
    return EmbodimentState.PeripersonalSpace.ObjectsInReach.Contains(ObjectID);
}

TArray<FSensoryInput> USensorimotorIntegration::PredictOutcome(const FMotorCommand& Action) const
{
    // Find matching contingency
    for (const FSensorimotorContingency& Contingency : LearnedContingencies)
    {
        if (Contingency.Action.ActionType == Action.ActionType)
        {
            return Contingency.ExpectedOutcome;
        }
    }

    return TArray<FSensoryInput>();
}

void USensorimotorIntegration::UpdateContingency(const FString& ContingencyID, 
                                                  const TArray<FSensoryInput>& ActualOutcome)
{
    for (FSensorimotorContingency& Contingency : LearnedContingencies)
    {
        if (Contingency.ContingencyIDString == ContingencyID)
        {
            Contingency.ActualOutcome = ActualOutcome;
            Contingency.PredictionError = ComputeSensoryDistance(Contingency.ExpectedOutcome, ActualOutcome);
            Contingency.ExperienceCount++;

            // Update confidence based on prediction error
            Contingency.Confidence = FMath::Lerp(Contingency.Confidence, 
                                                  1.0f - Contingency.PredictionError, 
                                                  0.1f);

            // Broadcast prediction error if significant
            if (Contingency.PredictionError > 0.3f)
            {
                OnPredictionError.Broadcast(ContingencyID, Contingency.PredictionError);
            }

            break;
        }
    }
}

float USensorimotorIntegration::GetPredictionError(const FString& ContingencyID) const
{
    for (const FSensorimotorContingency& Contingency : LearnedContingencies)
    {
        if (Contingency.ContingencyIDString == ContingencyID)
        {
            return Contingency.PredictionError;
        }
    }
    return 0.0f;
}

F4EEmbodimentState USensorimotorIntegration::Get4EState() const
{
    return EmbodimentState;
}

float USensorimotorIntegration::GetEmbodimentLevel(EEmbodimentDimension Dimension) const
{
    switch (Dimension)
    {
        case EEmbodimentDimension::Embodied:
            return EmbodimentState.EmbodiedLevel;
        case EEmbodimentDimension::Embedded:
            return EmbodimentState.EmbeddedLevel;
        case EEmbodimentDimension::Enacted:
            return EmbodimentState.EnactedLevel;
        case EEmbodimentDimension::Extended:
            return EmbodimentState.ExtendedLevel;
        default:
            return 0.0f;
    }
}

void USensorimotorIntegration::RegisterExtendedTool(const FString& ToolID)
{
    if (!EmbodimentState.ExtendedTools.Contains(ToolID))
    {
        EmbodimentState.ExtendedTools.Add(ToolID);
    }
}

void USensorimotorIntegration::UnregisterExtendedTool(const FString& ToolID)
{
    EmbodimentState.ExtendedTools.Remove(ToolID);
}

float USensorimotorIntegration::GetOverallEmbodiment() const
{
    return EmbodimentState.OverallEmbodiment;
}

void USensorimotorIntegration::ProcessSensoryIntegration(float DeltaTime)
{
    SensoryTimer += DeltaTime;
    if (SensoryTimer >= SensoryIntegrationRate)
    {
        SensoryTimer -= SensoryIntegrationRate;

        // Update body schema
        UpdateBodySchema();

        // Update peripersonal space
        UpdatePeripersonalSpace();

        // Integrate sensory inputs
        IntegrateSensoryInputs();

        // Clear old inputs
        ClearOldInputs(5.0f);
    }
}

void USensorimotorIntegration::ProcessMotorExecution(float DeltaTime)
{
    MotorTimer += DeltaTime;
    if (MotorTimer >= MotorExecutionRate)
    {
        MotorTimer -= MotorExecutionRate;

        // Execute highest priority command
        if (PendingCommands.Num() > 0)
        {
            CurrentCommand = PendingCommands[0];
            PendingCommands.RemoveAt(0);
            ExecuteMotorCommand(CurrentCommand);
        }
    }
}

void USensorimotorIntegration::ProcessAffordanceDetection(float DeltaTime)
{
    static float AffordanceTimer = 0.0f;
    AffordanceTimer += DeltaTime;

    if (AffordanceTimer >= 0.5f) // Detect every 0.5 seconds
    {
        AffordanceTimer = 0.0f;
        DetectAffordances();
        UpdateAffordanceScores();
    }
}

void USensorimotorIntegration::ProcessPredictiveCoding(float DeltaTime)
{
    // Update active contingencies with current sensory state
    for (FSensorimotorContingency& Contingency : EmbodimentState.ActiveContingencies)
    {
        // Compare predicted vs actual
        float Error = ComputeSensoryDistance(Contingency.ExpectedOutcome, CurrentInputs);
        Contingency.PredictionError = FMath::Lerp(Contingency.PredictionError, Error, 0.1f);
    }
}

void USensorimotorIntegration::IntegrateSensoryInputs()
{
    // Compute integrated salience across modalities
    TMap<ESensoryModality, float> ModalitySalience;

    for (const FSensoryInput& Input : CurrentInputs)
    {
        if (ModalitySalience.Contains(Input.Modality))
        {
            ModalitySalience[Input.Modality] = FMath::Max(ModalitySalience[Input.Modality], Input.Salience);
        }
        else
        {
            ModalitySalience.Add(Input.Modality, Input.Salience);
        }
    }

    // Update wisdom component with integrated salience
    if (WisdomComponent)
    {
        for (auto& Pair : ModalitySalience)
        {
            FString ModalityName = UEnum::GetValueAsString(Pair.Key);
            WisdomComponent->UpdateSalience(ModalityName, Pair.Value * 0.1f);
        }
    }
}

void USensorimotorIntegration::ExecuteMotorCommand(const FMotorCommand& Command)
{
    // Create contingency for this action
    FSensorimotorContingency Contingency;
    Contingency.ContingencyIDString = GenerateContingencyID();
    Contingency.Action = Command;
    Contingency.ExpectedOutcome = PredictOutcome(Command);
    Contingency.Confidence = 0.5f;

    EmbodimentState.ActiveContingencies.Add(Contingency);

    // Limit active contingencies
    while (EmbodimentState.ActiveContingencies.Num() > 10)
    {
        EmbodimentState.ActiveContingencies.RemoveAt(0);
    }
}

void USensorimotorIntegration::UpdateAffordanceScores()
{
    // Update affordance scores based on current context
    for (FDetectedAffordance& Aff : DetectedAffordancesLegacy)
    {
        // Update contextual relevance based on wisdom component
        if (WisdomComponent)
        {
            FSalienceLandscape Landscape = WisdomComponent->GetSalienceLandscape();
            if (Landscape.FocusTarget == Aff.ObjectID)
            {
                Aff.ContextualRelevance = 1.0f;
            }
        }

        // Update availability based on body schema
        float Distance = FVector::Dist(EmbodimentState.BodySchema.Position, Aff.Location);
        Aff.Availability = FMath::Clamp(1.0f - Distance / AffordanceDetectionRadius, 0.0f, 1.0f);
    }
}

void USensorimotorIntegration::Update4EState(float DeltaTime)
{
    UpdateEmbodiedLevel();
    UpdateEmbeddedLevel();
    UpdateEnactedLevel();
    UpdateExtendedLevel();

    // Compute overall embodiment
    EmbodimentState.OverallEmbodiment = (EmbodimentState.EmbodiedLevel +
                                          EmbodimentState.EmbeddedLevel +
                                          EmbodimentState.EnactedLevel +
                                          EmbodimentState.ExtendedLevel) / 4.0f;
}

void USensorimotorIntegration::UpdateEmbodiedLevel()
{
    // Embodied level based on body schema coherence
    float StabilityScore = EmbodimentState.BodySchema.Stability;
    float EnergyScore = EmbodimentState.BodySchema.EnergyLevel;
    float LimbCount = EmbodimentState.BodySchema.LimbTransforms.Num() > 0 ? 1.0f : 0.5f;

    EmbodimentState.EmbodiedLevel = (StabilityScore + EnergyScore + LimbCount) / 3.0f;
}

void USensorimotorIntegration::UpdateEmbeddedLevel()
{
    // Embedded level based on environmental coupling
    float AffordanceCount = FMath::Min(1.0f, DetectedAffordancesLegacy.Num() * 0.1f);
    float ObjectsInReach = FMath::Min(1.0f, EmbodimentState.PeripersonalSpace.ObjectsInReach.Num() * 0.1f);
    float SensoryRichness = FMath::Min(1.0f, CurrentInputs.Num() * 0.05f);

    EmbodimentState.EmbeddedLevel = (AffordanceCount + ObjectsInReach + SensoryRichness) / 3.0f;
}

void USensorimotorIntegration::UpdateEnactedLevel()
{
    // Enacted level based on sensorimotor contingencies
    float ContingencyCount = FMath::Min(1.0f, LearnedContingencies.Num() * 0.05f);

    float AvgConfidence = 0.0f;
    for (const FSensorimotorContingency& C : LearnedContingencies)
    {
        AvgConfidence += C.Confidence;
    }
    if (LearnedContingencies.Num() > 0)
    {
        AvgConfidence /= LearnedContingencies.Num();
    }

    float ActionActivity = PendingCommands.Num() > 0 || CurrentCommand.CommandID.Len() > 0 ? 1.0f : 0.3f;

    EmbodimentState.EnactedLevel = (ContingencyCount + AvgConfidence + ActionActivity) / 3.0f;
}

void USensorimotorIntegration::UpdateExtendedLevel()
{
    // Extended level based on tool use
    float ToolCount = FMath::Min(1.0f, EmbodimentState.ExtendedTools.Num() * 0.2f);

    EmbodimentState.ExtendedLevel = ToolCount;
}

float USensorimotorIntegration::ComputeSensoryDistance(const TArray<FSensoryInput>& A, 
                                                        const TArray<FSensoryInput>& B) const
{
    if (A.Num() == 0 && B.Num() == 0)
    {
        return 0.0f;
    }

    if (A.Num() == 0 || B.Num() == 0)
    {
        return 1.0f;
    }

    // Simple distance based on intensity differences
    float TotalDiff = 0.0f;
    int32 Comparisons = 0;

    for (const FSensoryInput& InputA : A)
    {
        for (const FSensoryInput& InputB : B)
        {
            if (InputA.Modality == InputB.Modality)
            {
                TotalDiff += FMath::Abs(InputA.Intensity - InputB.Intensity);
                ++Comparisons;
            }
        }
    }

    return Comparisons > 0 ? TotalDiff / Comparisons : 1.0f;
}

FString USensorimotorIntegration::GenerateContingencyID() const
{
    return FString::Printf(TEXT("CONT_%d_%d"), ++const_cast<USensorimotorIntegration*>(this)->ContingencyIDCounter, 
                           FMath::RandRange(1000, 9999));
}

FString USensorimotorIntegration::GenerateAffordanceID() const
{
    return FString::Printf(TEXT("AFF_%d_%d"), ++const_cast<USensorimotorIntegration*>(this)->AffordanceIDCounter, 
                           FMath::RandRange(1000, 9999));
}
