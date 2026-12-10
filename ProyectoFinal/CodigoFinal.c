#define F_CPU 16000000UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define BAUD 9600
#define UBRR_VAL 103
#define RX_BUF_SIZE 128
#define MAX_LEN 80
#define MAX_STACK 32

// Ring buffer para recepcion UART
volatile uint8_t rx_buf[RX_BUF_SIZE];
volatile uint8_t rx_head = 0;
volatile uint8_t rx_tail = 0;
volatile bool rx_overflow = false;

// UART por registros e interrupcion
void uart_init(void) {
    UBRR0H = (uint8_t)(UBRR_VAL >> 8);
    UBRR0L = (uint8_t)(UBRR_VAL & 0xFF);
    UCSR0A = 0x00;
    UCSR0B = (1 << RXEN0) | (1 << TXEN0) | (1 << RXCIE0); // RX, TX e interrupcion RX
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);               // Trama 8N1
}

ISR(USART_RX_vect) {
    uint8_t dato = UDR0;
    uint8_t next = (rx_head + 1) % RX_BUF_SIZE;
    if (next != rx_tail) {
        rx_buf[rx_head] = dato;
        rx_head = next;
    }
    else{
        rx_overflow = true;
    }
}

void uart_putc(char c) {
    while (!(UCSR0A & (1 << UDRE0)));
    UDR0 = c;
}

void uart_puts(const char *s) {
    while (*s) uart_putc(*s++);
}

void uart_putnum(int32_t n) {
    char buf[11];
    uint32_t num;
    int i = 0;

    if (n < 0) {
        uart_putc('-');
        num = (uint32_t)(-(int64_t)n);
    } else {
        num = (uint32_t)n;
    }

    if (num == 0) {
        uart_putc('0');
        return;
    }

    while (num > 0) {
        buf[i++] = (num % 10) + '0';
        num /= 10;
    }

    while (i > 0) uart_putc(buf[--i]);
}


// Shunting yard con evalucacion rpn en pila
int precedencia(char op) {
    if (op == '*' || op == '/') return 2;
    if (op == '+' || op == '-') return 1;
    return 0;
}

// Saca un operador de op_pila y dos numeros de val_pila para operar
const char* reducir_pila(int32_t *val_pila, int *val_top, char *op_pila, int *op_top) {
    if (*val_top < 1) return "Error: sintaxis invalida";

    char op = op_pila[(*op_top)--];
    int32_t b = val_pila[(*val_top)--];
    int32_t a = val_pila[(*val_top)--];

    int64_t resultado;

    if (op == '+') resultado = (int64_t)a + b;
    else if (op == '-') resultado = (int64_t)a - b;
    else if (op == '*') resultado = (int64_t)a * b;
    else if (op == '/') {
        if (b == 0) return "Error: division por cero";
        if (a == INT32_MIN && b == -1)
            return "Error: desbordamiento numerico";
        resultado = a / b;
    }
    else return "Error: operador invalido";

    if (resultado > INT32_MAX || resultado < INT32_MIN)
        return "Error: desbordamiento numerico";

    val_pila[++(*val_top)] = (int32_t)resultado;

    return NULL;
}

// Devuelve NULL si tuvo exito, o el mensaje de error en caso contrario
const char* evaluar(const char *expr, int32_t *resultado) {
    int32_t val_pila[MAX_STACK];
    char op_pila[MAX_STACK];
    int val_top = -1, op_top = -1;
    bool esperando_num = true;
    const char *err;

    for (int i = 0; expr[i] != '\0'; ) {
        char c = expr[i];

        if (c == ' ' || c == '\t') { i++; continue; }

        // 1. Numero entero
        if (isdigit((unsigned char)c) || (c == '-' && esperando_num)) {

            bool negativo = false;

            if (c == '-') {
            negativo = true;
                i++;

                if (!isdigit((unsigned char)expr[i]))
                    return "Error: sintaxis invalida";
            }

            if (!esperando_num)
                return "Error: sintaxis invalida";

            int64_t num = 0;

            while (isdigit((unsigned char)expr[i])) {
                int digito = expr[i] - '0';

                num = num * 10 + digito;

                if ((!negativo && num > INT32_MAX) ||
                    (negativo && num > 2147483648LL))
                    return "Error: numero fuera de rango";

                i++;
            }

            if (negativo)
                num = -num;

            if (val_top >= MAX_STACK - 1)
                return "Error: desbordamiento de pila";

            val_pila[++val_top] = (int32_t)num;

            esperando_num = false;
            continue;
        }

        // 2. Parentesis izquierdo
        if (c == '(') {
            if (!esperando_num) return "Error: sintaxis invalida";
            if (op_top >= MAX_STACK - 1) return "Error: desbordamiento de pila";
            op_pila[++op_top] = '(';
            i++;
            continue;
        }

        // 3. Parentesis derecho
        if (c == ')') {
            if (esperando_num) return "Error: sintaxis invalida";
            while (op_top >= 0 && op_pila[op_top] != '(') {
                err = reducir_pila(val_pila, &val_top, op_pila, &op_top);
                if (err) return err;
            }
            if (op_top < 0) return "Error: parentesis desbalanceados";
            op_top--; // Descartar '('
            esperando_num = false;
            i++;
            continue;
        }

        // 4. Operadores
        if (c == '+' || c == '-' || c == '*' || c == '/') {
            if(esperando_num){
                return "Error: sintaxis invalida";
            }

            while (op_top >= 0 && op_pila[op_top] != '(' &&
                   precedencia(op_pila[op_top]) >= precedencia(c)) {
                err = reducir_pila(val_pila, &val_top, op_pila, &op_top);
                if (err) return err;
            }
            if (op_top >= MAX_STACK - 1) return "Error: desbordamiento de pila";
            op_pila[++op_top] = c;
            esperando_num = true;
            i++;
            continue;
        }

        return "Error: caracter invalido";
    }

    if (esperando_num) return "Error: sintaxis invalida";

    while (op_top >= 0) {
        if (op_pila[op_top] == '(') return "Error: parentesis desbalanceados";
        err = reducir_pila(val_pila, &val_top, op_pila, &op_top);
        if (err) return err;
    }

    if (val_top != 0) return "Error: sintaxis invalida";
    *resultado = val_pila[0];
    return NULL;
}

// Control de la pantalla y del bucle principal
void procesar_linea(const char *linea) {
    if (linea[0] == '\0') return;

    if (strcmp(linea, "help") == 0) {
        uart_puts("Operadores: + - * / ( ) | Enteros 32-bit | Max: 80 chars\r\n");
        uart_puts("Comandos: help, clear\r\n");
        return;
    }
    if (strcmp(linea, "clear") == 0) {
        uart_puts("\033[2J\033[H");
        return;
    }

    int32_t res = 0;
    TCNT1 = 0;
    const char *error = evaluar(linea, &res);
    uint16_t ticks = TCNT1; // 1 tick = 0.5 us (16 MHz / prescaler 8)

    if (error) {
        uart_puts(error);
        uart_puts("\r\n");
    } else {
        uart_puts("= ");
        uart_putnum(res);
        uart_puts(" [");
        uart_putnum(ticks / 2);
        uart_putc('.');
        uart_putnum((ticks % 2) * 5);
        uart_puts(" us]\r\n");
    }
}

int main(void) {
    char linea[MAX_LEN + 1];
    uint8_t idx = 0;
    bool excedida = false, ultimo_cr = false;

    uart_init();
    TCCR1A = 0x00;
    TCCR1B = (1 << CS11); // Timer1 en modo normal, prescaler = 8
    sei();

    uart_puts("\r\nShell ATmega328P lista ('help' para ayuda)\r\n> ");

    while (1) {
        if(rx_overflow){
            cli();
            rx_head = 0;
            rx_tail = 0;
            rx_overflow = false;
            sei();

            idx = 0;
            excedida = false;

            uart_puts("\r\nError: desbrodamiento del buffer UART \r\n ");
        }
        if (rx_head != rx_tail) {
            uint8_t c = rx_buf[rx_tail];
            rx_tail = (rx_tail + 1) % RX_BUF_SIZE;

            if (c == '\n' && ultimo_cr) { ultimo_cr = false; continue; }
            ultimo_cr = (c == '\r');

            if (c == '\r' || c == '\n') {
                uart_puts("\r\n");
                if (excedida) {
                    uart_puts("Error: expresion excede 80 caracteres\r\n");
                } else {
                    linea[idx] = '\0';
                    procesar_linea(linea);
                }
                idx = 0;
                excedida = false;
                uart_puts("> ");
            } else if (c == '\b' || c == 127) {
                if (idx > 0 && !excedida) { idx--; uart_puts("\b \b"); }
            } else if (idx < MAX_LEN) {
                linea[idx++] = (char)c;
                uart_putc((char)c);
            } else {
                excedida = true;
            }
        }
    }
}
