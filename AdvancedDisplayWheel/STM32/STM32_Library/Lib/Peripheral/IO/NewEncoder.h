/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * NewEncoder.h
 */
#ifndef NEWENCODER_H_
#define NEWENCODER_H_

#include "stm32g4xx_hal.h" // Adapt this to your STM32 type

#define STATE_MASK 0b00000111
#define DELTA_MASK 0b00011000
#define INCREMENT_DELTA 0b00001000
#define DECREMENT_DELTA 0b00010000
#define DEBOUNCE_TIME_MS 5

//#define FULL_PULSE 0
//#define HALF_PULSE 1
//#define SINGLE_SIDE_PULSE 2

namespace eEncoderType {
enum eEncoderType {
	FULL_PULSE = 0, HALF_PULSE = 1, SINGLE_SIDE_PULSE = 2
};
}

class NewEncoder {

public:
	enum EncoderClick {
		NoClick, DownClick, UpClick
	};

	struct EncoderState {
		int16_t currentValue = 0;
		EncoderClick currentClick = NoClick;
	};

private:
	using EncoderCallBack = void(*)(NewEncoder*, const volatile EncoderState*, void*);
	using encoderStateTransition = uint8_t[4];

public:
	NewEncoder(GPIO_TypeDef *pinA_port, uint16_t pinA, GPIO_TypeDef *pinB_port,
			uint16_t pinB, int16_t minValue, int16_t maxValue,
			int16_t initalValue, eEncoderType::eEncoderType type, bool isCW =
					false);
	NewEncoder();
	virtual ~NewEncoder();
	virtual bool begin();
	virtual void configure(GPIO_TypeDef *pinA_port, uint16_t pinA,
			GPIO_TypeDef *pinB_port, uint16_t pinB, int16_t minValue,
			int16_t maxValue, int16_t initalValue,
			eEncoderType::eEncoderType type, bool isCW = false);
	virtual void end();
	bool enabled() const;
	void attachCallback(EncoderCallBack cback, void *uPtr = nullptr);
	bool getState(EncoderState &state);
	bool getAndSet(int16_t val, EncoderState &Oldstate, EncoderState &Newstate);
	bool newSettings(int16_t newMin, int16_t newMax, int16_t newCurrent,
			EncoderState &state);

	NewEncoder(const NewEncoder&) = delete; // delete copy constructor. no copying allowed
	NewEncoder& operator=(const NewEncoder&) = delete; // delete operator=(). no assignment allowed

protected:
// This function may be implemented in an inherited class to customize the increment/decrement and min/max behavior.
// See the source code and CustomEncoder example
// Caution - this function is called in interrupt context.
	virtual void updateValue(uint8_t updatedState);

	volatile int16_t _minValue = 0, _maxValue = 0;
	volatile EncoderState liveState;
	volatile bool stateChanged;
	EncoderState localState;
	bool configured = false;

private:

	uint8_t _lastAStates = 0;
	uint8_t _lastBStates = 0;

	uint32_t _lastInterruptTimePinA = 0;
	uint32_t _lastInterruptTimePinB = 0;

	eEncoderType::eEncoderType _encoderType = eEncoderType::FULL_PULSE;

	bool active = false;
	bool _isCW;

	GPIO_TypeDef *_pinA_port;
	uint16_t _pinA;
	GPIO_TypeDef *_pinB_port;
	uint16_t _pinB;
	const encoderStateTransition *tablePtr = nullptr;
	volatile uint8_t _aPinValue, _bPinValue;
	volatile uint8_t currentStateVariable;
	volatile bool clickUp = false;
	volatile bool clickDown = false;

	static const encoderStateTransition fullPulseTransitionTable[];
	static const encoderStateTransition halfPulseTransitionTable[];

	EncoderCallBack callBackPtr = nullptr;
	void *userPointer = nullptr;

// -------- Deprecated Public Functions ---------
public:

	void pinChangeHandler(uint8_t index);
	void aPinChange();
	void bPinChange();

	int16_t setValue(int16_t);

	int16_t getValue();

	int16_t operator=(int16_t val);

	int16_t getAndSet(int16_t val = 0);

	operator int16_t() const;

	bool upClick();

	bool downClick();

	bool newSettings(int16_t newMin, int16_t newMax, int16_t newCurrent);
};

#endif /* NEWENCODER_H_ */
