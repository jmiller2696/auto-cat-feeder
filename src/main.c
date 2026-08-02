//0:Power 1: NEgative: 2 & 3: servo data

#define F_CPU 1000000UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <avr/wdt.h>
#include <util/delay.h>
#include <stdint.h>

// 1 period = ~ 8 seconds
#define WATCHDOG_PERIODS_PER_OP 1UL
#define SERVO_MIN_POSITION 15
#define SERVO_MAX_POSITION 30

// Pin 5 & 6
#define servoOneSigPin PB0
#define servoTwoSigPin PB1

static volatile uint8_t watchdog_fired = 0;

ISR(WDT_vect) {
  watchdog_fired = 1;
}

//Using timer 0 to control both pins
static void servo_timer_init() {
  DDRB |= (1 << servoOneSigPin) | (1 << servoTwoSigPin);
  PORTB &= ~((1 << servoOneSigPin) | (1 << servoTwoSigPin));

  // Clear timer controls reg & counter
  TCCR0A = 0;
  TCCR0B = 0;
  TCNT0 = 0;

  // PWM Mode 3 - 64 Prescaler - TOP at 255 
  TCCR0A |= (1 << WGM01) | (1 << WGM00) | (1<< COM0A1) | (1 << COM0B1);
  TCCR0B |= (1 << CS01) | (1 << CS00);

  // width
  OCR0A = SERVO_MAX_POSITION;
  OCR0B = SERVO_MIN_POSITION;
}

static void servo_timer_stop() {
  TCCR0B = 0;
  TCCR0A = 0;
  TCNT0 = 0;
  PORTB &= ~((1 << servoOneSigPin) | (1 << servoTwoSigPin));


}

// ~ 15 MIN ----30 MAX
static void servo_set_position(uint8_t pulse_counts) {
  OCR0B = pulse_counts;
  OCR0A = SERVO_MIN_POSITION + SERVO_MAX_POSITION - pulse_counts;
}

static void operate_servo() {
  servo_timer_init();
  servo_set_position(SERVO_MIN_POSITION);
  _delay_ms(2500);
  servo_set_position(SERVO_MAX_POSITION);
  _delay_ms(2500);
  servo_set_position(SERVO_MIN_POSITION);
  _delay_ms(2500);
  servo_timer_stop();
}

void watchdogTimerInit() {
  // save current interrupt state 
  uint8_t savedSREG;
  savedSREG = SREG;

  // disable interrupts during protected write sequence
  cli();

  // reset the watchdog counter
  wdt_reset();

  // clear watchdog reset flag
  MCUSR &= ~(1 << WDRF);

  // Begin configuration (write sequence)
  WDTCR = (1 << WDCE) | (1 << WDE);

  // configure: generate an interrupt & do not reset the processor (WDE set back to 0 here) (WDE & WDIE) - ~ 8 seconds (WDP3:0)
  WDTCR = (1 << WDIE) | (1 << WDP3) | (1 << WDP0);

  // restore the previous inturrpt state
  SREG = savedSREG;
}

void watchdogTimerStop() {
  uint8_t savedSREG;
  savedSREG = SREG;

  cli();
  wdt_reset();

  //clear wdt reset flag
  MCUSR &= ~ (1 << WDRF);

  // begin protected write sequence
  WDTCR = (1 << WDCE) | (1 <<WDE);

  //disable all watchdog functions
  WDTCR = 0;

  SREG = savedSREG;
}

static uint8_t sleepForOneWatchDogPeriod() {
  watchdog_fired = 0;
  //disable ADC
  ADCSRA &= ~(1 << ADEN);

  set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  cli();

  // configure WDT for ~ 8 seconds
  watchdogTimerInit();

  //enables sleep mode
  sleep_enable();

  // enable interrupts before going to sleep
  sei();

  // put cpu to sleep
  sleep_cpu();

  // EXECUTION RESUMES ON AN INTERRUPT
  sleep_disable();

  watchdogTimerStop();

  return watchdog_fired;

}

static void sleepForFourHours() {
  uint32_t completedPeriods = 0;
    while (completedPeriods < WATCHDOG_PERIODS_PER_OP) {
      // increment counter if the watchdag caused the wakeup
      if (sleepForOneWatchDogPeriod()) {
        completedPeriods++;
      }
    }
}


void setup() {
  // clear previous watchdog reset condition
  MCUSR &= ~ (1 << WDRF);
  watchdogTimerStop();
  DDRB |= (1 << servoOneSigPin) | (1 << servoTwoSigPin);
  PORTB &= ~((1 << servoOneSigPin) | (1 << servoTwoSigPin));
  // Timer0 OFF until servos are needed
  TCCR0A = 0;
  TCCR0B = 0;
  TCNT0 = 0;
  
  sei();
}

int main() {

  setup();

  while(1) {
    sleepForFourHours();
    operate_servo();
  }

  return 0;

}