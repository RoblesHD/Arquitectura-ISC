#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#define F_CPU 16000000UL

uint8_t debounce(void){
    if (!(PIND & (1 << PD2))){
        _delay_ms(100);

        if (!(PIND & (1 << PD2))) return 1;
    }
    return 0;
}

ISR(INT0_vect){
    EIMSK &= ~(1 << INT0);
    if (debounce()){
        PORTB ^= (1 << PB0);

        while (!(PIND & (1 << PD2))){}
        _delay_ms(100);
    }
    EIFR = (1 << INTF0);
    EIMSK |= (1 << INT0);
}

int main(void){
    DDRB |= (1 << DDB0);
    DDRD &= ~(1 << DDD2);
    PORTD |= (1 << PORTD2);
    EICRA = 0; // Lowlevel
    EIFR = (1 << INTF0);
    EIMSK = (1 << INT0);

    sei();

    while (1){}
}
