#ifndef _PARSER_H_
#define _PARSER_H_

typedef struct {
	char command[12];
	int8_t (*callback)(uint8_t inout, char * params);
} cmd_t;


extern const cmd_t polecenia_at[] PROGMEM;


extern void parse_data(char * pBuf);

#endif // _PARSER_H_
