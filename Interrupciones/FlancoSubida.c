#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#define F_CPU 16000000UL

ISR(INT0_vect){
    EIMSK &= ~(1 << INT0);
    _delay_ms(100);
    if (PIND & (1 << PD2))  PORTB ^= (1 << PB0);

    EIFR = (1 << INTF0);
    EIMSK |= (1 << INT0);
}

int main(void){
    DDRB |= (1 << DDB0);
    DDRD &= ~(1 << DDD2);
    PORTD |= (1 << PORTD2);
    EICRA = (1 << ISC01) | (1 << ISC00); // Flanco subida
    EIFR = (1 << INTF0);
    EIMSK = (1 << INT0);

    sei();

    while (1) {}
}
