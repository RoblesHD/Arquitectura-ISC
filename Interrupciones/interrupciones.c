
#include <avr/io.h>
#include <avr/interrupt.h>

ISR(INT0_vect){
    PORTB ^= (1 << PORTB0);
}

int main(void)
{
    DDRB |= (1 << DDB0); // Pin PB0 como salida.
    DDRD &= ~(1 << DDD2); // Entrada: pin D2.
    PORTD |= (1 << PORTD2); // Pull-up.
    //EICRA = (1 << ISC01);  // Flanco de bajada.
    //EICRA = (1 << ISC01) | (1 << ISC00); //Flanco de subida
    EICRA = (1 << ISC00); //Cualquier cambio
    //EICRA = 0; //LOW LEVEL
    EIFR = (1 << INTF0); // Limpia la bandera.
    EIMSK = (1 << INT0); // Activa INT0.

    sei();  // Activa interrupciones globales.

    while (1){

    }
}
