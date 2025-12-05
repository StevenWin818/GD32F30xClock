#include "main.h"

void SoftSPI_Pin_Init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    gpio_init(GPIOA,GPIO_MODE_OUT_PP,GPIO_OSPEED_MAX,GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5);
    LCD_SCL(1);
    LCD_D_C(1);
    LCD_RST(1);
}

void  SendDataSPI(unsigned char dat)
{  
//   unsigned char i;
//   
//   for(i=0;i<8;i++)			
//   {  
//      if( (dat&0x80)!=0 ) LCD_SDA(1);else LCD_SDA(0);
//      dat <<= 1;
//	  LCD_SCL(0);LCD_SCL(1);
//   }
    if(dat & (1 << 7))LCD_SDA(1);else LCD_SDA(0);
    LCD_SCL(0);LCD_SCL(1);
    if(dat & (1 << 6))LCD_SDA(1);else LCD_SDA(0);
    LCD_SCL(0);LCD_SCL(1);
    if(dat & (1 << 5))LCD_SDA(1);else LCD_SDA(0);
    LCD_SCL(0);LCD_SCL(1);
    if(dat & (1 << 4))LCD_SDA(1);else LCD_SDA(0);
    LCD_SCL(0);LCD_SCL(1);
    if(dat & (1 << 3))LCD_SDA(1);else LCD_SDA(0);
    LCD_SCL(0);LCD_SCL(1);
    if(dat & (1 << 2))LCD_SDA(1);else LCD_SDA(0);
    LCD_SCL(0);LCD_SCL(1);
    if(dat & (1 << 1))LCD_SDA(1);else LCD_SDA(0);
    LCD_SCL(0);LCD_SCL(1);
    if(dat & (1 << 0))LCD_SDA(1);else LCD_SDA(0);
    LCD_SCL(0);LCD_SCL(1);
}
void WriteComm(unsigned int i)
{

    LCD_nCS(0);
	LCD_D_C(0);
	SendDataSPI(i);
	LCD_nCS(1);
}
void WriteData(unsigned int i)
{
    LCD_nCS(0);
	LCD_D_C(1);
	SendDataSPI(i);
	LCD_nCS(1);
}
void WriteDispData(unsigned char DataH,unsigned char DataL)
{
	 //CS0=0;
	 SendDataSPI(DataH);
	 SendDataSPI(DataL);
	 //CS0=1;
}
void LCD_Init(void)
{
	//CS0=0;
	LCD_RST(1);  
	msDelay(200);
	
	LCD_RST(0);
	msDelay(800);

	LCD_RST(1);
	msDelay(800);

    WriteComm(0xfd);//private_access
    WriteData(0x06);
    WriteData(0x08);


    ////osc 11.2K 45.87M 	
    WriteComm(0x60);//	
    WriteData(0x01);//osc_user_adj[3:0] 07
    WriteData(0x01);//
    WriteData(0x01);//01

    WriteComm(0x61);//	
    WriteData(0x07);//00
    WriteData(0x04);//

    //bias
    WriteComm(0x62);//bias setting	
    WriteData(0x00);//01
    WriteData(0x44);//04	44
    WriteData(0x40);//44	65	40
    WriteData(0x01);//06	vref_adj

    WriteComm(0x63);//
    WriteData(0x41);//
    WriteData(0x07);//
    WriteData(0x12);//
    WriteData(0x12);//

    WriteComm(0x64);//
    WriteData(0x37);//

    //VSP
    WriteComm(0x65);//Pump1=4.7MHz //PUMP1 VSP
    WriteData(0x09);//D6-5:pump1_clk[1:0] clamp  28	2b
    WriteData(0x10);//6.26	
    WriteData(0x21);

    //VSN
    WriteComm(0x66);	//pump=2 AVCL		  
    WriteData(0x09); //clamp  08	 0b	 09
    WriteData(0x10);	//10
    WriteData(0x21);

    //add source_neg_time
    WriteComm(0x67);//pump_sel
    WriteData(0x20);//21	20
    WriteData(0x40);

    //gamma vap/van
    WriteComm(0x68);//gamma vap/van
    WriteData(0x90);//78-90-af	 9f
    WriteData(0x30);//	
    WriteData(0x77);//23 
    WriteData(0x5F);//07

    WriteComm(0xb1);//frame rate 	
    WriteData(0x0F);//0x0f fr_h[5:0]   0F
    WriteData(0x02);//0x02 fr_v[4:0]   02
    WriteData(0x01);//0x04 fr_div[2:0] 03

    WriteComm(0xB4);
    WriteData(0x01);	//2dot 

    ////porch
    WriteComm(0xB5);
    WriteData(0x02);//0x02 vfp[6:0]	
    WriteData(0x02);//0x02 vbp[6:0]	
    WriteData(0x0a);//0x0A hfp[6:0]	
    WriteData(0x14);//0x14 hbp[6:0]

    WriteComm(0xB6);	
    WriteData(0x44);//
    WriteData(0x01);//
    WriteData(0x9f);//
    WriteData(0x00);//
    WriteData(0x02);//

    ////gamme sel 						
    WriteComm(0xdf);//	
    WriteData(0x11);//gofc_gamma_en_sel=1

    ////gamma_test1	A1#_wangly
    //3030b_gamma_new_12.18
    //GAMMA---------------------------------/////////////
    WriteComm(0xe0); //gmama set 2.2
    WriteData(0x05); //PKP0[4:0] 			
    WriteData(0x09); //PKP2[4:0] 			
    WriteData(0x0e); //PKP3[4:0] 			 
    WriteData(0x09); //PKP4[4:0] 		
    WriteData(0x0c); //PKP5[4:0] 			 
    WriteData(0x0a); //PKP6[4:0] 	        
    WriteData(0x10); //PKP6[4:0] 	 
    WriteComm(0xe3);
    WriteData(0x1d); //PKN0[4:0] 	   
    WriteData(0x14); //PKN1[4:0] 		
    WriteData(0x0e); //PKN2[4:0] 	          
    WriteData(0x0c); //PKN3[4:0] 			
    WriteData(0x0B); //PKN4[4:0] 		 
    WriteData(0x0d); //PKN5[4:0] 		
    WriteData(0x0A); //PKN6[4:0] 		 
    WriteData(0x0b); //PKN6[4:0] 		 
    WriteComm(0xe1);
    WriteData(0x1e); //PRP0[6:0]   			
    WriteData(0x5d); //PRP1[6:0]   			 
    WriteComm(0xe4);												 
    WriteData(0x6c); //PRN0[6:0]  	                 
    WriteData(0x1d); //PRN1[6:0] 		
    WriteComm(0xe2);
    WriteData(0x05); //VRP0[5:0]    		 
    WriteData(0x0C); //VRP1[5:0]       		 
    WriteData(0x16); //VRP2[5:0]  		 
    WriteData(0x30); //VRP3[5:0]  		  
    WriteData(0x39); //VRP4[5:0]  				 
    WriteData(0x3B); //VRP5[5:0]  	 		
    WriteComm(0xe5);
    WriteData(0x3f); //VRN0[5:0] 	  		    
    WriteData(0x39); //VRN1[5:0]  				  
    WriteData(0x3a); //VRN2[5:0] 			  
    WriteData(0x15); //VRN3[5:0] 			  
    WriteData(0x05); //VRN4[5:0]  	 			  
    WriteData(0x05); //VRN5[5:0] 	 
    //GAMMA---------------------------------/////////////
    //source

    WriteComm(0xE6);
    WriteData(0x00);
    WriteData(0xff);//SC_EN_START[7:0]  f0	

    WriteComm(0xE7);	
    WriteData(0x01);//CS_START[3:0]  01	
    WriteData(0x04);//scdt_inv_sel cs_vp_en	
    WriteData(0x03);//CS1_WIDTH[7:0]	12
    WriteData(0x03);//CS2_WIDTH[7:0]	12
    WriteData(0x00);//PREC_START[7:0]  06 	
    WriteData(0x12);//PREC_WIDTH[7:0]  12

    WriteComm(0xE8);	//source
    WriteData(0x00); //VCMP_OUT_EN	 81-vcmp/vref_output pad
    WriteData(0x70);	//chopper_sel[6:4]
    WriteData(0x00); //gchopper_sel[6:4]	 60

    ////gate 
    WriteComm(0xEc);	
    WriteData(0x52);//47  43

    WriteComm(0xF1);	
    WriteData(0x00);//te_pol	tem_extend

    WriteComm(0xfd);	
    WriteData(0xfa);	
    WriteData(0xfc);

    WriteComm(0x3a);	
    WriteData(0x05);//SH 0x66

    WriteComm(0x35);	
    WriteData(0x00);
                                
    WriteComm(0x36);//bgr_[3]
    WriteData(0x00);//c0

    WriteComm(0x11); // exit sleep
    msDelay(200);
    WriteComm(0x29); // display on
    msDelay(10);
}

void BlockWrite(unsigned int Xstart,unsigned int Xend,unsigned int Ystart,unsigned int Yend)
{
	//ILI9163C

	Ystart +=20;	
	Yend +=20;
	
	
	WriteComm(0x2A);             
	WriteData(Xstart>>8);             
	WriteData(Xstart);             
	WriteData(Xend>>8);             
	WriteData(Xend);             
	
	WriteComm(0x2B);             
	WriteData(Ystart>>8);             
	WriteData(Ystart);             
	WriteData(Yend>>8);             
	WriteData(Yend);   
	
	WriteComm(0x2c);
}

#define     COL 240
#define     ROW 280
void DispColor(unsigned int color)
{
	unsigned int i,j;

	BlockWrite(0,COL-1,0,ROW-1);
	//CLKSEL = 0x03;	
	LCD_nCS(0); 
	LCD_D_C(1);
	//RD0=1;

	for(i=0;i<ROW;i++)
	{
	    for(j=0;j<COL;j++)
		{    
			SendDataSPI(color>>8);
			SendDataSPI(color);
		}
	}
 //CLKSEL = 0x00;	
	LCD_nCS(1); 
}

void PutPixel(unsigned int x,unsigned int y,unsigned int color)
{
	BlockWrite(x,x,y,y);

	LCD_nCS(0);
	//RD0=1;
	LCD_D_C(1);
	
	SendDataSPI(color>>8); 
	SendDataSPI(color);
  
	LCD_nCS(1);	 
}
