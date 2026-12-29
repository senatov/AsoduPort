.MODEL LARGE

MSCBFDSK_TEXT segment BYTE public 'CODE'
MSCBFDSK_TEXT ends
_DATA segment word public 'data'
public Base_Address
Base_Address DW ?
Min          dw ?
Max          dw ?
_DATA ends
_CONST segment word public 'const'
_CONST ends
_BSS segment word public 'bss'
_BSS ends
  dgroup group _CONST, _BSS, _DATA
  assume CS: _TEXT, DS: DGROUP, SS: DGROUP, ES: DGROUP
_TEXT segment

Acp_Base_Addr equ 320h
public _I_Port
_I_Port proc far
   push bp
   mov  bp,sp
   sub  sp,4
   push di
   push si
	mov     bx,[bp+6]    ;  //Com1 = 0, Com2 - 2
	mov     ax,40h
	mov     es,ax
	mov     dx,es:[bx]
	mov     Base_Address,dx
; baud rate register
	add     dx,3
	mov     al,10000000b
	out     dx,al
	dec     dx
	dec     dx
	mov     al,0
	out     dx,al
	dec     dx
	mov     al,0ch      ;baud rate for all ports
	out     dx,al
; line control register
	mov     al,0
	or      al,11b      ;word length 8 bits
;        or      al,100b     ;2 stop bits
	add     dx,3        ;control register
	out     dx,al       ;initialize
; interrupt enable register
	mov     dx,Base_Address
	inc     dx          ;interrupt register address
	mov     al,0        ;No interrupt permitted !
	out     dx,al
  mov     ax,Base_Address
  pop     si
  pop     di
  mov     sp,bp
  pop     bp
  ret
_I_Port ENDP

; ******************  Filtering Read_ACP **************
public _Rd_Acp_One_Count
_Rd_Acp_One_Count proc far
   push bp
   mov  bp,sp
   sub  sp,4
   push cx
   push dx

   mov  cx,[bp+6]   ;attempts number limit : when no access to ACP return -1
   mov  dx,[bp+8]   ;Acp_Base_Address

   mov  ax,0
   out  dx,ax
   inc  dx
Test_Ready: in   al,dx
	    test al,20h
	    je   Get_Count
	  loop Test_Ready
	  mov  ax,0ffffh
	  jmp  Exit_One_Count
Get_Count:
      dec  dx
      in   ax,dx
      push ax
      mov  ax,1
      out  dx,al
      pop  ax
      shl  al,1
      shl  al,1
      and  ah,0fh
      shr  ax,1
      shr  ax,1    ;Now [ax] contains result
Exit_One_Count:
   pop  dx
   pop  cx
   mov  sp,bp
   pop  bp
   ret
_Rd_Acp_One_Count endp

; *********************  Average with Min & Max ****************
public _Rd_Acp
_Rd_Acp PROC FAR
   push bp
   mov  bp,sp
   sub  sp,4
   push si
   push bx
   push cx
   push dx
   push di
   mov  cx,[bp+6]   ;evaluations number
       inc  cx      ;Min & Max to be droped
       inc  cx
       mov  ax,30000
       mov  Min,ax
       mov  ax,0
       mov  Max,ax
   mov  si,[bp+8]   ;attempts number limit : when no access to ACP return -1
   mov  bx,0        ;di - summation register
   mov  dx,[bp+12]  ;Acp_Base_Address
;   mov  dx,Acp_Base_Addr
Main_Loop:
      mov  ax,0
      out  dx,ax
      inc  dx
      push cx
      mov  cx,si
Repeate:
	 in   al,dx
	 test al,20h
	 je   Read_ACP
	 loop Repeate
	 pop  cx
	 mov  ax,0ffffh
	 jmp  Exit
Read_ACP:
      pop  cx
      dec  dx
      in   ax,dx
      push ax
      mov  ax,1
      out  dx,al
      pop  ax
      shl  al,1
      shl  al,1
      and  ah,0fh
      shr  ax,1
      shr  ax,1
	      mov di,Min
	      cmp ax,di
	      jnl Test_Max
	      mov Min,ax
Test_Max:     mov di,Max
	      cmp ax,di
	      jl  Summation
	      mov Max,ax
Summation:
      add  bx,ax
      loop Main_Loop
   mov  di,Max
   sub  bx,di
   mov  di,Min
   sub  bx,di
   mov  cx,[bp+10]       ;evaluations number is power of 2.
   mov  ax,bx            ;CX - shifts to get average
   shr  ax,cl
Exit:
   pop  di
   pop  dx
   pop  cx
   pop  bx
   pop  si
   mov  sp,bp
   pop  bp
   ret
_Rd_Acp ENDP

 PUBLIC _Send_Cr
_Send_Cr proc far
   push bp
   mov  bp,sp
   sub  sp,4
   mov  dx,[bp+6]   ;base address - first parameter
   mov  ax,[bp+8]   ;character to sent  - second parameter
   out  dx,al       ;send character
   mov  sp,bp
   pop  bp
   ret
_Send_Cr endp
_TEXT ends
end

