#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TechvizAnchorButton.generated.h"

class ATechvizPlayerController;
class UDynamicCameraAnchorComponent;
class UButton;
class UTextBlock;

/**
 * Button of a room camera in the map view: a pill with the room name; a click moves the camera there.
 * Built in C++ (no Widget Blueprint needed). A Blueprint subclass may restyle it: bind a UButton named "Button" and a
 * UTextBlock named "Label" in the designer and they are used instead.
 */
UCLASS()
class TECHVIZFRAMEWORK_API UTechvizAnchorButton : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(ATechvizPlayerController* InController, UDynamicCameraAnchorComponent* InAnchor, const FText& InLabel);

	UFUNCTION(BlueprintPure, Category = "Techviz|Map")
	UDynamicCameraAnchorComponent* GetAnchor() const { return Anchor.Get(); }

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(BlueprintReadOnly, Category = "Techviz|Map", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Button;

	UPROPERTY(BlueprintReadOnly, Category = "Techviz|Map", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

private:
	UFUNCTION()
	void HandleClicked();

	TWeakObjectPtr<ATechvizPlayerController> Controller;
	TWeakObjectPtr<UDynamicCameraAnchorComponent> Anchor;
};
