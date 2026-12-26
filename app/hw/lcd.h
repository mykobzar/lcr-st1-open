#ifndef LCD_H
#define LCD_H
void lcd_init(void);                 /* the panel stays dark until lcd_on() */
void lcd_on(void);                   /* after the first picture: the panel memory is random at power-on */
#endif
