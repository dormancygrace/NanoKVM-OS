	.arch armv8-a+simd
	.text
	.balign 64
	.globl loop0
loop0:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	add x4,x4,x3
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop1
loop1:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop2
loop2:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop3
loop3:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop4
loop4:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop5
loop5:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop6
loop6:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop7
loop7:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop8
loop8:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop9
loop9:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop10
loop10:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop11
loop11:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop12
loop12:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop13
loop13:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop14
loop14:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop15
loop15:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop16
loop16:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop17
loop17:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop18
loop18:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop19
loop19:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop20
loop20:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop21
loop21:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop22
loop22:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop23
loop23:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop24
loop24:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop25
loop25:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop26
loop26:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop27
loop27:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop28
loop28:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop29
loop29:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop30
loop30:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop31
loop31:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop32
loop32:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop33
loop33:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop34
loop34:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop35
loop35:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop36
loop36:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop37
loop37:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop38
loop38:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop39
loop39:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop40
loop40:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop41
loop41:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop42
loop42:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop43
loop43:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop44
loop44:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop45
loop45:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop46
loop46:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop47
loop47:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop48
loop48:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop49
loop49:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop50
loop50:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop51
loop51:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop52
loop52:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop53
loop53:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop54
loop54:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q4, [x1]
	ldr q6, [x1]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	smlsl v18.4s, v6.4h, v2.4h
	sqrdmulh v7.8h, v19.8h, v3.h[2]
	ldr q19, [x1]
	smlsl2 v20.4s, v6.8h, v2.8h
	sqrdmulh v6.8h, v21.8h, v3.h[2]
	rshrn v16.4h, v16.4s, #0xf
	add v5.8h, v5.8h, v5.8h
	rshrn v18.4h, v18.4s, #0xf
	uaddw v7.8h, v7.8h, v19.8b
	add v4.8h, v4.8h, v4.8h
	uaddw2 v6.8h, v6.8h, v19.16b
	rshrn2 v16.8h, v17.4s, #0xf
	sqrdmulh v5.8h, v5.8h, v3.h[3]
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun v20.8b, v7.8h
	sqrdmulh v4.8h, v4.8h, v3.h[3]
	uaddw v7.8h, v16.8h, v19.8b
	uaddw v5.8h, v5.8h, v19.8b
	uaddw2 v16.8h, v18.8h, v19.16b
	sqxtun2 v20.16b, v6.8h
	uaddw2 v4.8h, v4.8h, v19.16b
	sqxtun v21.8b, v7.8h
	sqxtun2 v21.16b, v16.8h
	sqxtun v22.8b, v5.8h
	sqxtun2 v22.16b, v4.8h
	st3 { v20.16b, v21.16b, v22.16b }, [x5], #48
	ldr q4, [x1, #16]
	ldr q6, [x1, #16]
	uaddw v5.8h, v0.8h, v4.8b
	uaddw2 v4.8h, v0.8h, v4.16b
	uaddw v7.8h, v0.8h, v6.8b
	uaddw2 v6.8h, v0.8h, v6.16b
	smull v16.4s, v5.4h, v1.4h
	smull2 v17.4s, v5.8h, v1.8h
	smull v18.4s, v4.4h, v1.4h
	add v19.8h, v7.8h, v7.8h
	smull2 v20.4s, v4.8h, v1.8h
	add v21.8h, v6.8h, v6.8h
	smlsl v16.4s, v7.4h, v2.4h
	smlsl2 v17.4s, v7.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop55
loop55:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop56
loop56:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop57
loop57:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop58
loop58:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop59
loop59:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop60
loop60:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop61
loop61:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop62
loop62:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop63
loop63:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop64
loop64:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop65
loop65:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop66
loop66:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop67
loop67:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop68
loop68:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop69
loop69:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop70
loop70:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop71
loop71:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop72
loop72:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop73
loop73:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop74
loop74:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop75
loop75:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop76
loop76:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop77
loop77:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop78
loop78:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop79
loop79:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop80
loop80:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop81
loop81:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop82
loop82:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop83
loop83:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop84
loop84:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop85
loop85:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop86
loop86:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop87
loop87:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop88
loop88:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop89
loop89:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop90
loop90:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop91
loop91:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop92
loop92:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop93
loop93:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop94
loop94:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop95
loop95:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop96
loop96:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop97
loop97:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop98
loop98:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop99
loop99:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop100
loop100:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop101
loop101:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop102
loop102:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop103
loop103:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop104
loop104:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop105
loop105:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop106
loop106:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop107
loop107:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop108
loop108:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop109
loop109:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop110
loop110:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop111
loop111:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop112
loop112:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop113
loop113:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop114
loop114:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop115
loop115:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop116
loop116:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop117
loop117:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop118
loop118:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop119
loop119:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop120
loop120:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop121
loop121:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop122
loop122:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop123
loop123:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop124
loop124:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop125
loop125:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop126
loop126:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop127
loop127:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop128
loop128:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop129
loop129:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop130
loop130:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop131
loop131:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop132
loop132:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop133
loop133:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop134
loop134:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop135
loop135:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop136
loop136:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop137
loop137:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop138
loop138:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop139
loop139:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop140
loop140:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop141
loop141:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop142
loop142:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop143
loop143:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop144
loop144:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop145
loop145:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop146
loop146:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop147
loop147:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop148
loop148:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop149
loop149:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop150
loop150:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	sub v2.4s, v20.4s, v16.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop151
loop151:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	sub v2.4s, v20.4s, v16.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop152
loop152:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	sub v2.4s, v20.4s, v16.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	add v16.4s, v16.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop153
loop153:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	sub v2.4s, v20.4s, v16.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	add v16.4s, v16.4s, v20.4s
	add v18.4s, v23.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop154
loop154:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	sub v2.4s, v20.4s, v16.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	add v16.4s, v16.4s, v20.4s
	add v18.4s, v23.4s, v18.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop155
loop155:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	sub v2.4s, v20.4s, v16.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	add v16.4s, v16.4s, v20.4s
	add v18.4s, v23.4s, v18.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	add v17.4s, v22.4s, v17.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop156
loop156:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	sub v2.4s, v20.4s, v16.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	add v16.4s, v16.4s, v20.4s
	add v18.4s, v23.4s, v18.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	add v17.4s, v22.4s, v17.4s
	add v19.4s, v21.4s, v19.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop157
loop157:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d5, d3, [x1, #96]
	ldp d18, d4, [x1, #80]
	ldp d6, d7, [x1, #64]
	smull v17.4s, v3.4h, v2.h[1]
	smull v3.4s, v3.4h, v0.h[1]
	ldr d16, [x1, #112]
	ldr d22, [x1, #80]
	smull v23.4s, v18.4h, v2.h[2]
	add v19.4h, v4.4h, v6.4h
	add v20.4h, v7.4h, v5.4h
	sub v4.4h, v6.4h, v4.4h
	add v6.4h, v18.4h, v16.4h
	smlal v3.4s, v22.4h, v1.h[2]
	smull v25.4s, v7.4h, v1.h[0]
	sshll v19.4s, v19.4h, #0xd
	smull v24.4s, v20.4h, v1.h[3]
	smull v20.4s, v20.4h, v2.h[0]
	smull v21.4s, v16.4h, v0.h[3]
	sshll v4.4s, v4.4h, #0xd
	smlal v17.4s, v22.4h, v0.h[1]
	smlsl v25.4s, v16.4h, v0.h[0]
	smlal v24.4s, v6.4h, v2.h[3]
	smlal v20.4s, v6.4h, v1.h[3]
	add v6.4s, v19.4s, v3.4s
	sub v3.4s, v19.4s, v3.4s
	smull v19.4s, v5.4h, v1.h[1]
	smlsl v23.4s, v5.4h, v0.h[2]
	smlsl v21.4s, v7.4h, v0.h[0]
	add v5.4s, v4.4s, v17.4s
	sub v4.4s, v4.4s, v17.4s
	add v7.4s, v25.4s, v20.4s
	smlsl v19.4s, v18.4h, v0.h[2]
	add v16.4s, v23.4s, v24.4s
	addhn v17.4h, v7.4s, v6.4s
	add v18.4s, v21.4s, v24.4s
	addhn v21.4h, v16.4s, v5.4s
	add v19.4s, v19.4s, v20.4s
	subhn v20.4h, v3.4s, v18.4s
	subhn v22.4h, v4.4s, v19.4s
	addhn2 v17.8h, v19.4s, v4.4s
	addhn2 v21.8h, v18.4s, v3.4s
	movi v4.8b, #0x80
	ldp d19, d26, [x1]
	subhn2 v20.8h, v5.4s, v16.4s
	subhn2 v22.8h, v6.4s, v7.4s
	sqrshrn v3.8b, v17.8h, #0x2
	sqrshrn v5.8b, v21.8h, #0x2
	ldp d17, d23, [x1, #48]
	smull v29.4s, v26.4h, v1.h[0]
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v22.8h, #0x2
	eor v16.8b, v3.8b, v4.8b
	eor v18.8b, v5.8b, v4.8b
	ldp d20, d25, [x1, #32]
	smull v24.4s, v17.4h, v0.h[1]
	eor v21.8b, v6.8b, v4.8b
	eor v7.8b, v7.8b, v4.8b
	add v27.4h, v20.4h, v19.4h
	zip1 v3.8b, v16.8b, v18.8b
	zip2 v4.8b, v16.8b, v18.8b
	smull v16.4s, v17.4h, v2.h[1]
	ldp d22, d17, [x1, #16]
	zip1 v5.8b, v21.8b, v7.8b
	sub v18.4h, v19.4h, v20.4h
	sshll v19.4s, v27.4h, #0xd
	smlal v24.4s, v22.4h, v1.h[2]
	zip2 v6.8b, v21.8b, v7.8b
	add v7.4h, v26.4h, v25.4h
	smlal v16.4s, v22.4h, v0.h[1]
	add v21.4h, v17.4h, v23.4h
	smull v27.4s, v25.4h, v1.h[1]
	add v20.4s, v19.4s, v24.4s
	sub v19.4s, v19.4s, v24.4s
	smull v22.4s, v7.4h, v1.h[3]
	smull v7.4s, v7.4h, v2.h[0]
	smull v24.4s, v23.4h, v0.h[3]
	smull v28.4s, v17.4h, v2.h[2]
	sshll v18.4s, v18.4h, #0xd
	smlsl v27.4s, v17.4h, v0.h[2]
	smlal v22.4s, v21.4h, v2.h[3]
	smlal v7.4s, v21.4h, v1.h[3]
	smlsl v24.4s, v26.4h, v0.h[0]
	smlsl v28.4s, v25.4h, v0.h[2]
	smlsl v29.4s, v23.4h, v0.h[0]
	add v17.4s, v18.4s, v16.4s
	sub v18.4s, v18.4s, v16.4s
	add v23.4s, v27.4s, v7.4s
	add v21.4s, v24.4s, v22.4s
	add v22.4s, v28.4s, v22.4s
	add v16.4s, v29.4s, v7.4s
	sub v1.4s, v19.4s, v21.4s
	sub v0.4s, v17.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	sub v7.4s, v18.4s, v23.4s
	sub v2.4s, v20.4s, v16.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	add v16.4s, v16.4s, v20.4s
	add v18.4s, v23.4s, v18.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	add v17.4s, v22.4s, v17.4s
	add v19.4s, v21.4s, v19.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[3], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop158
loop158:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop159
loop159:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop160
loop160:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop161
loop161:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop162
loop162:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop163
loop163:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop164
loop164:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop165
loop165:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop166
loop166:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop167
loop167:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop168
loop168:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop169
loop169:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop170
loop170:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop171
loop171:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop172
loop172:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop173
loop173:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop174
loop174:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop175
loop175:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop176
loop176:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop177
loop177:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop178
loop178:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop179
loop179:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop180
loop180:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop181
loop181:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop182
loop182:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop183
loop183:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop184
loop184:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop185
loop185:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop186
loop186:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop187
loop187:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop188
loop188:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop189
loop189:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop190
loop190:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop191
loop191:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop192
loop192:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop193
loop193:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop194
loop194:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop195
loop195:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop196
loop196:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop197
loop197:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop198
loop198:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop199
loop199:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop200
loop200:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop201
loop201:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop202
loop202:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop203
loop203:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop204
loop204:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop205
loop205:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop206
loop206:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop207
loop207:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop208
loop208:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop209
loop209:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop210
loop210:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop211
loop211:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop212
loop212:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop213
loop213:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop214
loop214:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop215
loop215:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop216
loop216:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop217
loop217:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop218
loop218:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop219
loop219:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop220
loop220:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop221
loop221:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop222
loop222:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop223
loop223:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop224
loop224:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	sub v0.4s, v19.4s, v17.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop225
loop225:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	sub v0.4s, v19.4s, v17.4s
	sub v2.4s, v3.4s, v16.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop226
loop226:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	sub v0.4s, v19.4s, v17.4s
	sub v2.4s, v3.4s, v16.4s
	sub v1.4s, v26.4s, v5.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop227
loop227:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	sub v0.4s, v19.4s, v17.4s
	sub v2.4s, v3.4s, v16.4s
	sub v1.4s, v26.4s, v5.4s
	sub v7.4s, v18.4s, v6.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop228
loop228:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	sub v0.4s, v19.4s, v17.4s
	sub v2.4s, v3.4s, v16.4s
	sub v1.4s, v26.4s, v5.4s
	sub v7.4s, v18.4s, v6.4s
	add v16.4s, v16.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop229
loop229:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	sub v0.4s, v19.4s, v17.4s
	sub v2.4s, v3.4s, v16.4s
	sub v1.4s, v26.4s, v5.4s
	sub v7.4s, v18.4s, v6.4s
	add v16.4s, v16.4s, v3.4s
	add v17.4s, v17.4s, v19.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop230
loop230:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	sub v0.4s, v19.4s, v17.4s
	sub v2.4s, v3.4s, v16.4s
	sub v1.4s, v26.4s, v5.4s
	sub v7.4s, v18.4s, v6.4s
	add v16.4s, v16.4s, v3.4s
	add v17.4s, v17.4s, v19.4s
	add v18.4s, v6.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop231
loop231:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d5, [x1, #64]
	ldp d17, d16, [x1, #80]
	sshll v6.4s, v3.4h, #0xd
	smull v3.4s, v5.4h, v2.h[0]
	smull v7.4s, v5.4h, v1.h[3]
	ldp d24, d25, [x1, #16]
	mov v4.16b, v6.16b
	smlal v3.4s, v16.4h, v1.h[3]
	smlal v7.4s, v16.4h, v2.h[3]
	mov v18.16b, v6.16b
	mov v19.16b, v6.16b
	smlsl v6.4s, v17.4h, v0.h[1]
	smlal v4.4s, v17.4h, v1.h[2]
	mov v20.16b, v3.16b
	smlal v3.4s, v5.4h, v1.h[0]
	smlal v18.4s, v17.4h, v0.h[1]
	mov v21.16b, v7.16b
	smlal v7.4s, v16.4h, v2.h[2]
	smlsl v19.4s, v17.4h, v1.h[2]
	smlsl v20.4s, v16.4h, v0.h[2]
	smlsl v21.4s, v5.4h, v0.h[0]
	addhn v5.4h, v3.4s, v4.4s
	addhn v16.4h, v7.4s, v18.4s
	subhn v17.4h, v19.4s, v21.4s
	addhn2 v5.8h, v20.4s, v6.4s
	addhn2 v16.8h, v21.4s, v19.4s
	subhn v6.4h, v6.4s, v20.4s
	movi v19.8b, #0x80
	subhn2 v17.8h, v18.4s, v7.4s
	sqrshrn v5.8b, v5.8h, #0x2
	sqrshrn v16.8b, v16.8h, #0x2
	subhn2 v6.8h, v4.4s, v3.4s
	ldp d7, d4, [x1]
	eor v3.8b, v5.8b, v19.8b
	eor v5.8b, v16.8b, v19.8b
	sshll v18.4s, v7.4h, #0xd
	sqrshrn v7.8b, v17.8h, #0x2
	sqrshrn v6.8b, v6.8h, #0x2
	smull v17.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	zip1 v20.8b, v3.8b, v5.8b
	zip2 v21.8b, v3.8b, v5.8b
	eor v5.8b, v7.8b, v19.8b
	eor v6.8b, v6.8b, v19.8b
	smlal v17.4s, v25.4h, v2.h[3]
	smlal v16.4s, v25.4h, v1.h[3]
	mov v3.16b, v18.16b
	mov v26.16b, v18.16b
	mov v19.16b, v18.16b
	zip1 v22.8b, v5.8b, v6.8b
	zip2 v23.8b, v5.8b, v6.8b
	mov v5.16b, v17.16b
	mov v6.16b, v16.16b
	smlsl v18.4s, v24.4h, v0.h[1]
	smlal v3.4s, v24.4h, v1.h[2]
	smlsl v26.4s, v24.4h, v1.h[2]
	smlal v19.4s, v24.4h, v0.h[1]
	st4 { v20.h, v21.h, v22.h, v23.h }[0], [x1]
	smlal v17.4s, v25.4h, v2.h[2]
	smlal v16.4s, v4.4h, v1.h[0]
	st4 { v20.h, v21.h, v22.h, v23.h }[1], [x1]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v6.4s, v25.4h, v0.h[2]
	st4 { v20.h, v21.h, v22.h, v23.h }[2], [x1]
	st4 { v20.h, v21.h, v22.h, v23.h }[3], [x1]
	sub v0.4s, v19.4s, v17.4s
	sub v2.4s, v3.4s, v16.4s
	sub v1.4s, v26.4s, v5.4s
	sub v7.4s, v18.4s, v6.4s
	add v16.4s, v16.4s, v3.4s
	add v17.4s, v17.4s, v19.4s
	add v18.4s, v6.4s, v18.4s
	add v19.4s, v5.4s, v26.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop232
loop232:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop233
loop233:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop234
loop234:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop235
loop235:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop236
loop236:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop237
loop237:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop238
loop238:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop239
loop239:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop240
loop240:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop241
loop241:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop242
loop242:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop243
loop243:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop244
loop244:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop245
loop245:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop246
loop246:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop247
loop247:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop248
loop248:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop249
loop249:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop250
loop250:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop251
loop251:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop252
loop252:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop253
loop253:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop254
loop254:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop255
loop255:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop256
loop256:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop257
loop257:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop258
loop258:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop259
loop259:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop260
loop260:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop261
loop261:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop262
loop262:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop263
loop263:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop264
loop264:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop265
loop265:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop266
loop266:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop267
loop267:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop268
loop268:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop269
loop269:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop270
loop270:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop271
loop271:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop272
loop272:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop273
loop273:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop274
loop274:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop275
loop275:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop276
loop276:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop277
loop277:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop278
loop278:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop279
loop279:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop280
loop280:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop281
loop281:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop282
loop282:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop283
loop283:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop284
loop284:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop285
loop285:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop286
loop286:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop287
loop287:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop288
loop288:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop289
loop289:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop290
loop290:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop291
loop291:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop292
loop292:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop293
loop293:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop294
loop294:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	ldr q0, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop295
loop295:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	ldr q0, [x1]
	raddhn2 v18.8h, v2.4s, v6.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop296
loop296:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	ldr q0, [x1]
	raddhn2 v18.8h, v2.4s, v6.4s
	raddhn2 v19.8h, v5.4s, v6.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop297
loop297:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	ldr q0, [x1]
	raddhn2 v18.8h, v2.4s, v6.4s
	raddhn2 v19.8h, v5.4s, v6.4s
	tbl v1.16b, { v23.16b, v24.16b, v25.16b, v26.16b }, v0.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop298
loop298:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	ldr q0, [x1]
	raddhn2 v18.8h, v2.4s, v6.4s
	raddhn2 v19.8h, v5.4s, v6.4s
	tbl v1.16b, { v23.16b, v24.16b, v25.16b, v26.16b }, v0.16b
	tbl v2.16b, { v27.16b, v28.16b, v29.16b, v30.16b }, v0.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop299
loop299:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	ldr q0, [x1]
	raddhn2 v18.8h, v2.4s, v6.4s
	raddhn2 v19.8h, v5.4s, v6.4s
	tbl v1.16b, { v23.16b, v24.16b, v25.16b, v26.16b }, v0.16b
	tbl v2.16b, { v27.16b, v28.16b, v29.16b, v30.16b }, v0.16b
	ldr q29, [x1, #112]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop300
loop300:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	ldr q0, [x1]
	raddhn2 v18.8h, v2.4s, v6.4s
	raddhn2 v19.8h, v5.4s, v6.4s
	tbl v1.16b, { v23.16b, v24.16b, v25.16b, v26.16b }, v0.16b
	tbl v2.16b, { v27.16b, v28.16b, v29.16b, v30.16b }, v0.16b
	ldr q29, [x1, #112]
	movi v28.2d, #0000000000000000
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop301
loop301:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld3 { v5.16b, v6.16b, v7.16b }, [x5], #48
	ushll2 v3.8h, v6.16b, #0x0
	ushll v1.8h, v7.8b, #0x0
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v0.8h, v7.16b, #0x0
	ushll v4.8h, v6.8b, #0x0
	ushll v20.8h, v5.8b, #0x0
	umull v21.4s, v3.4h, v9.4h
	umull2 v23.4s, v1.8h, v13.8h
	umull2 v17.4s, v19.8h, v13.8h
	umull2 v25.4s, v0.8h, v13.8h
	umull v22.4s, v1.4h, v8.4h
	umull v24.4s, v0.4h, v8.4h
	umull v7.4s, v19.4h, v8.4h
	umull v18.4s, v4.4h, v9.4h
	umull v6.4s, v20.4h, v8.4h
	umull2 v16.4s, v20.8h, v13.8h
	umlal v21.4s, v19.4h, v31.4h
	umlsl2 v23.4s, v20.8h, v11.8h
	umlsl2 v25.4s, v19.8h, v11.8h
	umlsl2 v17.4s, v3.8h, v14.8h
	umlsl v22.4s, v20.4h, v11.4h
	umlsl v24.4s, v19.4h, v11.4h
	umlsl v7.4s, v3.4h, v14.4h
	umull2 v2.4s, v4.8h, v9.8h
	umull2 v5.4s, v3.8h, v9.8h
	umlal v18.4s, v20.4h, v31.4h
	umlsl v6.4s, v4.4h, v14.4h
	umlsl2 v16.4s, v4.8h, v14.8h
	umlal v21.4s, v0.4h, v10.4h
	umlsl2 v23.4s, v4.8h, v12.8h
	umlsl2 v25.4s, v3.8h, v12.8h
	umlsl2 v17.4s, v0.8h, v15.8h
	umlsl v22.4s, v4.4h, v12.4h
	umlsl v24.4s, v3.4h, v12.4h
	umlsl v7.4s, v0.4h, v15.4h
	umlal2 v2.4s, v20.8h, v31.8h
	umlal2 v5.4s, v19.8h, v31.8h
	umlal v18.4s, v1.4h, v10.4h
	umlsl v6.4s, v1.4h, v15.4h
	umlsl2 v16.4s, v1.8h, v15.8h
	raddhn v19.4h, v21.4s, v28.4s
	add v21.4s, v23.4s, v29.4s
	add v23.4s, v25.4s, v29.4s
	add v3.4s, v17.4s, v29.4s
	add v20.4s, v22.4s, v29.4s
	add v22.4s, v24.4s, v29.4s
	add v4.4s, v7.4s, v29.4s
	umlal2 v2.4s, v1.8h, v10.8h
	umlal2 v5.4s, v0.8h, v10.8h
	raddhn v18.4h, v18.4s, v28.4s
	ushr v26.4s, v23.4s, #0x10
	add v0.4s, v6.4s, v29.4s
	add v1.4s, v16.4s, v29.4s
	ushr v30.4s, v3.4s, #0x10
	ushr v25.4s, v22.4s, #0x10
	movi v6.2d, #0000000000000000
	ushr v29.4s, v4.4s, #0x10
	ushr v24.4s, v21.4s, #0x10
	ushr v28.4s, v1.4s, #0x10
	ushr v23.4s, v20.4s, #0x10
	ushr v27.4s, v0.4s, #0x10
	ldr q0, [x1]
	raddhn2 v18.8h, v2.4s, v6.4s
	raddhn2 v19.8h, v5.4s, v6.4s
	tbl v1.16b, { v23.16b, v24.16b, v25.16b, v26.16b }, v0.16b
	tbl v2.16b, { v27.16b, v28.16b, v29.16b, v30.16b }, v0.16b
	ldr q29, [x1, #112]
	movi v28.2d, #0000000000000000
	uzp1 v3.16b, v18.16b, v19.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop302
loop302:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop303
loop303:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop304
loop304:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop305
loop305:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop306
loop306:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop307
loop307:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop308
loop308:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop309
loop309:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop310
loop310:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop311
loop311:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop312
loop312:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop313
loop313:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop314
loop314:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop315
loop315:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop316
loop316:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop317
loop317:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop318
loop318:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop319
loop319:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop320
loop320:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop321
loop321:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop322
loop322:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop323
loop323:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop324
loop324:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop325
loop325:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop326
loop326:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop327
loop327:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop328
loop328:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop329
loop329:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop330
loop330:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop331
loop331:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop332
loop332:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop333
loop333:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop334
loop334:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop335
loop335:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop336
loop336:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop337
loop337:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop338
loop338:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop339
loop339:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop340
loop340:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	shrn2 v19.16b, v16.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop341
loop341:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	shrn2 v19.16b, v16.8h, #0x4
	rshrn v20.8b, v17.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop342
loop342:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	shrn2 v19.16b, v16.8h, #0x4
	rshrn v20.8b, v17.8h, #0x4
	shrn2 v21.16b, v6.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop343
loop343:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	shrn2 v19.16b, v16.8h, #0x4
	rshrn v20.8b, v17.8h, #0x4
	shrn2 v21.16b, v6.8h, #0x4
	rshrn v22.8b, v7.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop344
loop344:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	shrn2 v19.16b, v16.8h, #0x4
	rshrn v20.8b, v17.8h, #0x4
	shrn2 v21.16b, v6.8h, #0x4
	rshrn v22.8b, v7.8h, #0x4
	rshrn2 v20.16b, v18.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop345
loop345:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	shrn2 v19.16b, v16.8h, #0x4
	rshrn v20.8b, v17.8h, #0x4
	shrn2 v21.16b, v6.8h, #0x4
	rshrn v22.8b, v7.8h, #0x4
	rshrn2 v20.16b, v18.8h, #0x4
	rshrn2 v22.16b, v5.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop346
loop346:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	shrn2 v19.16b, v16.8h, #0x4
	rshrn v20.8b, v17.8h, #0x4
	shrn2 v21.16b, v6.8h, #0x4
	rshrn v22.8b, v7.8h, #0x4
	rshrn2 v20.16b, v18.8h, #0x4
	rshrn2 v22.16b, v5.8h, #0x4
	st2 { v19.16b, v20.16b }, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop347
loop347:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q4, [x1, #1008]
	ldur q5, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q7, [x1]
	umull v17.8h, v4.8b, v0.8b
	ldr q16, [x1]
	ldr q18, [x1]
	ushll2 v19.8h, v5.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v7.8b, v0.8b
	ushll2 v22.8h, v16.16b, #0x0
	ushll2 v23.8h, v18.16b, #0x0
	uaddw v5.8h, v17.8h, v5.8b
	uaddw v6.8h, v17.8h, v6.8b
	umlal2 v19.8h, v4.16b, v1.16b
	uaddw v16.8h, v21.8h, v16.8b
	umlal2 v20.8h, v4.16b, v1.16b
	uaddw v4.8h, v21.8h, v18.8b
	mov v17.16b, v5.16b
	umlal2 v22.8h, v7.16b, v1.16b
	umlal2 v23.8h, v7.16b, v1.16b
	mov v7.16b, v6.16b
	mov v18.16b, v19.16b
	mla v17.8h, v16.8h, v2.8h
	mla v16.8h, v5.8h, v2.8h
	mov v5.16b, v20.16b
	mla v7.8h, v4.8h, v2.8h
	mla v4.8h, v6.8h, v2.8h
	mla v18.8h, v22.8h, v2.8h
	mla v22.8h, v19.8h, v2.8h
	add v6.8h, v16.8h, v3.8h
	mla v5.8h, v23.8h, v2.8h
	mla v23.8h, v20.8h, v2.8h
	add v4.8h, v4.8h, v3.8h
	add v16.8h, v22.8h, v3.8h
	shrn v19.8b, v6.8h, #0x4
	add v6.8h, v23.8h, v3.8h
	shrn v21.8b, v4.8h, #0x4
	shrn2 v19.16b, v16.8h, #0x4
	rshrn v20.8b, v17.8h, #0x4
	shrn2 v21.16b, v6.8h, #0x4
	rshrn v22.8b, v7.8h, #0x4
	rshrn2 v20.16b, v18.8h, #0x4
	rshrn2 v22.16b, v5.8h, #0x4
	st2 { v19.16b, v20.16b }, [x1]
	st2 { v21.16b, v22.16b }, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop348
loop348:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop349
loop349:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop350
loop350:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop351
loop351:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop352
loop352:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop353
loop353:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop354
loop354:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop355
loop355:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop356
loop356:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop357
loop357:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop358
loop358:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop359
loop359:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop360
loop360:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop361
loop361:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop362
loop362:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop363
loop363:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop364
loop364:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop365
loop365:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop366
loop366:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop367
loop367:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop368
loop368:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop369
loop369:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop370
loop370:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop371
loop371:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop372
loop372:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop373
loop373:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop374
loop374:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop375
loop375:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop376
loop376:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop377
loop377:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop378
loop378:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop379
loop379:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop380
loop380:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop381
loop381:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop382
loop382:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop383
loop383:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop384
loop384:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop385
loop385:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop386
loop386:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop387
loop387:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop388
loop388:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop389
loop389:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop390
loop390:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop391
loop391:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop392
loop392:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop393
loop393:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop394
loop394:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop395
loop395:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop396
loop396:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop397
loop397:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop398
loop398:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop399
loop399:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop400
loop400:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q6, [x1]
	ldr q5, [x1]
	ldr q4, [x1]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	sqrdmulh v7.8h, v7.8h, v0.h[2]
	add v21.8h, v5.8h, v5.8h
	smlsl v19.4s, v5.4h, v2.4h
	smlsl2 v20.4s, v5.8h, v2.8h
	rshrn v5.4h, v17.4s, #0xf
	sqrdmulh v17.8h, v21.8h, v0.h[2]
	uaddw v7.8h, v7.8h, v4.8b
	rshrn2 v5.8h, v18.4s, #0xf
	add v16.8h, v16.8h, v16.8h
	sqxtun v21.8b, v7.8h
	rshrn v18.4h, v19.4s, #0xf
	sqrdmulh v7.8h, v16.8h, v0.h[3]
	uaddw2 v16.8h, v17.8h, v4.16b
	uaddw v5.8h, v5.8h, v4.8b
	rshrn2 v18.8h, v20.4s, #0xf
	sqxtun2 v21.16b, v16.8h
	add v6.8h, v6.8h, v6.8h
	sqxtun v22.8b, v5.8h
	uaddw v7.8h, v7.8h, v4.8b
	sqrdmulh v5.8h, v6.8h, v0.h[3]
	uaddw2 v6.8h, v18.8h, v4.16b
	sqxtun2 v22.16b, v6.8h
	sqxtun v23.8b, v7.8h
	uaddw2 v4.8h, v5.8h, v4.16b
	sqxtun2 v23.16b, v4.8h
	st3 { v21.16b, v22.16b, v23.16b }, [x5], #48
	ldr q6, [x1, #16]
	ldr q5, [x1, #16]
	ldr q4, [x1, #16]
	uaddw v16.8h, v3.8h, v6.8b
	uaddw v7.8h, v3.8h, v5.8b
	smull v17.4s, v16.4h, v1.4h
	smull2 v18.4s, v16.8h, v1.8h
	uaddw2 v6.8h, v3.8h, v6.16b
	uaddw2 v5.8h, v3.8h, v5.16b
	smlsl v17.4s, v7.4h, v2.4h
	smlsl2 v18.4s, v7.8h, v2.8h
	add v7.8h, v7.8h, v7.8h
	smull v19.4s, v6.4h, v1.4h
	smull2 v20.4s, v6.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop401
loop401:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop402
loop402:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop403
loop403:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop404
loop404:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop405
loop405:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop406
loop406:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop407
loop407:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop408
loop408:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop409
loop409:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop410
loop410:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop411
loop411:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop412
loop412:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop413
loop413:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop414
loop414:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop415
loop415:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop416
loop416:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop417
loop417:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop418
loop418:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop419
loop419:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop420
loop420:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop421
loop421:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop422
loop422:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop423
loop423:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop424
loop424:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop425
loop425:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop426
loop426:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop427
loop427:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop428
loop428:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop429
loop429:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop430
loop430:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop431
loop431:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop432
loop432:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop433
loop433:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop434
loop434:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop435
loop435:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop436
loop436:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop437
loop437:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop438
loop438:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop439
loop439:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop440
loop440:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop441
loop441:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop442
loop442:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop443
loop443:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop444
loop444:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop445
loop445:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop446
loop446:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop447
loop447:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop448
loop448:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop449
loop449:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop450
loop450:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop451
loop451:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop452
loop452:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop453
loop453:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop454
loop454:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop455
loop455:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop456
loop456:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop457
loop457:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop458
loop458:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop459
loop459:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop460
loop460:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop461
loop461:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop462
loop462:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop463
loop463:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop464
loop464:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop465
loop465:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop466
loop466:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop467
loop467:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop468
loop468:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop469
loop469:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop470
loop470:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop471
loop471:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop472
loop472:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop473
loop473:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop474
loop474:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop475
loop475:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop476
loop476:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop477
loop477:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop478
loop478:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop479
loop479:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop480
loop480:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop481
loop481:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop482
loop482:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop483
loop483:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop484
loop484:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop485
loop485:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop486
loop486:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop487
loop487:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop488
loop488:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop489
loop489:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop490
loop490:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop491
loop491:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop492
loop492:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop493
loop493:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop494
loop494:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	add v1.4s, v18.4s, v25.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop495
loop495:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	add v1.4s, v18.4s, v25.4s
	add v0.4s, v19.4s, v17.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop496
loop496:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	add v1.4s, v18.4s, v25.4s
	add v0.4s, v19.4s, v17.4s
	sub v16.4s, v17.4s, v19.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop497
loop497:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	add v1.4s, v18.4s, v25.4s
	add v0.4s, v19.4s, v17.4s
	sub v16.4s, v17.4s, v19.4s
	sub v18.4s, v25.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop498
loop498:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	add v1.4s, v18.4s, v25.4s
	add v0.4s, v19.4s, v17.4s
	sub v16.4s, v17.4s, v19.4s
	sub v18.4s, v25.4s, v18.4s
	sub v17.4s, v27.4s, v21.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop499
loop499:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	add v1.4s, v18.4s, v25.4s
	add v0.4s, v19.4s, v17.4s
	sub v16.4s, v17.4s, v19.4s
	sub v18.4s, v25.4s, v18.4s
	sub v17.4s, v27.4s, v21.4s
	sub v19.4s, v24.4s, v22.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop500
loop500:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	add v1.4s, v18.4s, v25.4s
	add v0.4s, v19.4s, v17.4s
	sub v16.4s, v17.4s, v19.4s
	sub v18.4s, v25.4s, v18.4s
	sub v17.4s, v27.4s, v21.4s
	sub v19.4s, v24.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop501
loop501:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d7, d3, [x1, #96]
	ldp d4, d16, [x1, #64]
	ldp d20, d5, [x1, #80]
	ldr d6, [x1, #80]
	smull v18.4s, v3.4h, v0.h[1]
	smull v3.4s, v3.4h, v2.h[1]
	ldr d17, [x1, #112]
	smull v23.4s, v7.4h, v1.h[1]
	add v19.4h, v5.4h, v4.4h
	sub v4.4h, v4.4h, v5.4h
	smull v24.4s, v20.4h, v2.h[2]
	sshll v5.4s, v19.4h, #0xd
	add v19.4h, v16.4h, v7.4h
	smlal v18.4s, v6.4h, v1.h[2]
	smlal v3.4s, v6.4h, v0.h[1]
	sshll v4.4s, v4.4h, #0xd
	smull v21.4s, v19.4h, v1.h[3]
	smull v6.4s, v19.4h, v2.h[0]
	add v19.4s, v5.4s, v18.4s
	sub v5.4s, v5.4s, v18.4s
	add v18.4h, v20.4h, v17.4h
	add v22.4s, v4.4s, v3.4s
	sub v3.4s, v4.4s, v3.4s
	smull v4.4s, v16.4h, v1.h[0]
	smlal v21.4s, v18.4h, v2.h[3]
	smlal v6.4s, v18.4h, v1.h[3]
	smull v18.4s, v17.4h, v0.h[3]
	smlsl v4.4s, v17.4h, v0.h[0]
	smlsl v24.4s, v7.4h, v0.h[2]
	smlsl v23.4s, v20.4h, v0.h[2]
	smlsl v18.4s, v16.4h, v0.h[0]
	add v4.4s, v4.4s, v6.4s
	add v17.4s, v24.4s, v21.4s
	addhn v16.4h, v4.4s, v19.4s
	add v7.4s, v18.4s, v21.4s
	add v6.4s, v23.4s, v6.4s
	addhn v18.4h, v17.4s, v22.4s
	subhn v20.4h, v5.4s, v7.4s
	addhn2 v16.8h, v6.4s, v3.4s
	subhn v3.4h, v3.4s, v6.4s
	addhn2 v18.8h, v7.4s, v5.4s
	subhn2 v20.8h, v22.4s, v17.4s
	subhn2 v3.8h, v19.4s, v4.4s
	sqrshrn v4.8b, v16.8h, #0x2
	sqrshrn v5.8b, v18.8h, #0x2
	movi v16.8b, #0x80
	sqrshrn v6.8b, v20.8h, #0x2
	sqrshrn v7.8b, v3.8h, #0x2
	eor v17.8b, v4.8b, v16.8b
	eor v18.8b, v5.8b, v16.8b
	eor v19.8b, v6.8b, v16.8b
	zip1 v3.8b, v17.8b, v18.8b
	eor v7.8b, v7.8b, v16.8b
	zip2 v4.8b, v17.8b, v18.8b
	zip1 v5.8b, v19.8b, v7.8b
	ldp d16, d22, [x1, #16]
	zip2 v6.8b, v19.8b, v7.8b
	ldp d7, d19, [x1, #48]
	ldp d17, d23, [x1]
	ldp d18, d21, [x1, #32]
	add v26.4h, v22.4h, v19.4h
	smull v20.4s, v7.4h, v0.h[1]
	smull v7.4s, v7.4h, v2.h[1]
	smull v28.4s, v22.4h, v2.h[2]
	add v24.4h, v18.4h, v17.4h
	smlal v20.4s, v16.4h, v1.h[2]
	smlal v7.4s, v16.4h, v0.h[1]
	sub v16.4h, v17.4h, v18.4h
	sshll v17.4s, v24.4h, #0xd
	add v18.4h, v23.4h, v21.4h
	sshll v16.4s, v16.4h, #0xd
	add v24.4s, v17.4s, v20.4s
	sub v17.4s, v17.4s, v20.4s
	smull v20.4s, v18.4h, v1.h[3]
	smull v18.4s, v18.4h, v2.h[0]
	add v25.4s, v16.4s, v7.4s
	sub v27.4s, v16.4s, v7.4s
	smlal v20.4s, v26.4h, v2.h[3]
	smlal v18.4s, v26.4h, v1.h[3]
	smull v7.4s, v19.4h, v0.h[3]
	smull v16.4s, v21.4h, v1.h[1]
	smull v26.4s, v23.4h, v1.h[0]
	smlsl v7.4s, v23.4h, v0.h[0]
	smlsl v16.4s, v22.4h, v0.h[2]
	smlsl v26.4s, v19.4h, v0.h[0]
	smlsl v28.4s, v21.4h, v0.h[2]
	add v19.4s, v7.4s, v20.4s
	add v21.4s, v16.4s, v18.4s
	add v22.4s, v26.4s, v18.4s
	add v18.4s, v28.4s, v20.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	add v7.4s, v22.4s, v24.4s
	add v2.4s, v21.4s, v27.4s
	add v1.4s, v18.4s, v25.4s
	add v0.4s, v19.4s, v17.4s
	sub v16.4s, v17.4s, v19.4s
	sub v18.4s, v25.4s, v18.4s
	sub v17.4s, v27.4s, v21.4s
	sub v19.4s, v24.4s, v22.4s
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop502
loop502:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop503
loop503:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop504
loop504:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop505
loop505:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop506
loop506:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop507
loop507:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop508
loop508:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop509
loop509:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop510
loop510:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop511
loop511:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop512
loop512:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop513
loop513:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop514
loop514:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop515
loop515:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop516
loop516:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop517
loop517:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop518
loop518:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop519
loop519:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop520
loop520:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop521
loop521:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop522
loop522:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop523
loop523:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop524
loop524:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop525
loop525:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop526
loop526:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop527
loop527:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop528
loop528:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop529
loop529:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop530
loop530:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop531
loop531:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop532
loop532:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop533
loop533:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop534
loop534:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop535
loop535:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop536
loop536:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop537
loop537:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop538
loop538:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop539
loop539:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop540
loop540:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop541
loop541:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop542
loop542:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop543
loop543:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop544
loop544:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop545
loop545:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop546
loop546:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop547
loop547:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop548
loop548:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop549
loop549:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop550
loop550:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop551
loop551:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop552
loop552:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop553
loop553:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop554
loop554:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop555
loop555:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop556
loop556:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop557
loop557:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop558
loop558:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop559
loop559:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop560
loop560:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop561
loop561:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop562
loop562:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop563
loop563:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop564
loop564:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop565
loop565:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop566
loop566:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	add v0.4s, v24.4s, v22.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop567
loop567:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	add v0.4s, v24.4s, v22.4s
	sub v16.4s, v22.4s, v24.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop568
loop568:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	add v0.4s, v24.4s, v22.4s
	sub v16.4s, v22.4s, v24.4s
	add v1.4s, v18.4s, v23.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop569
loop569:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	add v0.4s, v24.4s, v22.4s
	sub v16.4s, v22.4s, v24.4s
	add v1.4s, v18.4s, v23.4s
	sub v18.4s, v23.4s, v18.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop570
loop570:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	add v0.4s, v24.4s, v22.4s
	sub v16.4s, v22.4s, v24.4s
	add v1.4s, v18.4s, v23.4s
	sub v18.4s, v23.4s, v18.4s
	add v2.4s, v19.4s, v7.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop571
loop571:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	add v0.4s, v24.4s, v22.4s
	sub v16.4s, v22.4s, v24.4s
	add v1.4s, v18.4s, v23.4s
	sub v18.4s, v23.4s, v18.4s
	add v2.4s, v19.4s, v7.4s
	sub v17.4s, v7.4s, v19.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop572
loop572:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	add v0.4s, v24.4s, v22.4s
	sub v16.4s, v22.4s, v24.4s
	add v1.4s, v18.4s, v23.4s
	sub v18.4s, v23.4s, v18.4s
	add v2.4s, v19.4s, v7.4s
	sub v17.4s, v7.4s, v19.4s
	add v7.4s, v20.4s, v21.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop573
loop573:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ld1 { v0.4h, v1.4h, v2.4h }, [x1]
	ldp d3, d4, [x1, #64]
	ldp d5, d6, [x1, #80]
	smull v7.4s, v4.4h, v1.h[3]
	smull v16.4s, v4.4h, v2.h[0]
	sshll v3.4s, v3.4h, #0xd
	smlal v7.4s, v6.4h, v2.h[3]
	smlal v16.4s, v6.4h, v1.h[3]
	mov v17.16b, v3.16b
	mov v18.16b, v3.16b
	mov v19.16b, v3.16b
	smlsl v3.4s, v5.4h, v0.h[1]
	smlal v17.4s, v5.4h, v1.h[2]
	smlsl v18.4s, v5.4h, v1.h[2]
	smlal v19.4s, v5.4h, v0.h[1]
	mov v5.16b, v7.16b
	mov v20.16b, v16.16b
	smlal v16.4s, v4.4h, v1.h[0]
	smlal v7.4s, v6.4h, v2.h[2]
	smlsl v5.4s, v4.4h, v0.h[0]
	smlsl v20.4s, v6.4h, v0.h[2]
	addhn v4.4h, v16.4s, v17.4s
	addhn v6.4h, v7.4s, v19.4s
	subhn v21.4h, v18.4s, v5.4s
	subhn v22.4h, v3.4s, v20.4s
	addhn2 v4.8h, v20.4s, v3.4s
	addhn2 v6.8h, v5.4s, v18.4s
	movi v18.8b, #0x80
	subhn2 v21.8h, v19.4s, v7.4s
	subhn2 v22.8h, v17.4s, v16.4s
	sqrshrn v3.8b, v4.8h, #0x2
	sqrshrn v4.8b, v6.8h, #0x2
	sqrshrn v7.8b, v21.8h, #0x2
	sqrshrn v16.8b, v22.8h, #0x2
	eor v17.8b, v3.8b, v18.8b
	eor v19.8b, v4.8b, v18.8b
	zip1 v3.8b, v17.8b, v19.8b
	eor v7.8b, v7.8b, v18.8b
	eor v16.8b, v16.8b, v18.8b
	zip2 v4.8b, v17.8b, v19.8b
	zip1 v5.8b, v7.8b, v16.8b
	ldp d19, d17, [x1, #16]
	zip2 v6.8b, v7.8b, v16.8b
	ldp d7, d16, [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[0], [x1]
	st4 { v3.h, v4.h, v5.h, v6.h }[1], [x1]
	smull v18.4s, v16.4h, v1.h[3]
	smull v20.4s, v16.4h, v2.h[0]
	sshll v7.4s, v7.4h, #0xd
	st4 { v3.h, v4.h, v5.h, v6.h }[2], [x1]
	smlal v18.4s, v17.4h, v2.h[3]
	smlal v20.4s, v17.4h, v1.h[3]
	mov v21.16b, v7.16b
	mov v22.16b, v7.16b
	mov v23.16b, v7.16b
	smlal v21.4s, v19.4h, v1.h[2]
	smlsl v22.4s, v19.4h, v1.h[2]
	smlal v23.4s, v19.4h, v0.h[1]
	mov v24.16b, v18.16b
	smlsl v7.4s, v19.4h, v0.h[1]
	mov v19.16b, v20.16b
	smlsl v24.4s, v16.4h, v0.h[0]
	smlsl v19.4s, v17.4h, v0.h[2]
	smlal v18.4s, v17.4h, v2.h[2]
	smlal v20.4s, v16.4h, v1.h[0]
	add v0.4s, v24.4s, v22.4s
	sub v16.4s, v22.4s, v24.4s
	add v1.4s, v18.4s, v23.4s
	sub v18.4s, v23.4s, v18.4s
	add v2.4s, v19.4s, v7.4s
	sub v17.4s, v7.4s, v19.4s
	add v7.4s, v20.4s, v21.4s
	sub v19.4s, v21.4s, v20.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop574
loop574:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop575
loop575:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop576
loop576:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop577
loop577:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop578
loop578:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop579
loop579:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop580
loop580:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop581
loop581:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop582
loop582:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop583
loop583:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop584
loop584:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop585
loop585:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop586
loop586:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop587
loop587:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop588
loop588:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop589
loop589:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop590
loop590:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop591
loop591:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop592
loop592:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop593
loop593:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop594
loop594:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop595
loop595:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop596
loop596:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop597
loop597:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop598
loop598:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop599
loop599:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop600
loop600:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop601
loop601:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop602
loop602:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop603
loop603:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop604
loop604:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop605
loop605:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop606
loop606:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop607
loop607:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop608
loop608:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop609
loop609:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop610
loop610:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop611
loop611:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop612
loop612:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop613
loop613:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop614
loop614:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop615
loop615:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop616
loop616:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop617
loop617:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop618
loop618:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop619
loop619:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop620
loop620:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop621
loop621:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop622
loop622:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop623
loop623:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop624
loop624:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop625
loop625:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop626
loop626:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop627
loop627:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop628
loop628:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop629
loop629:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop630
loop630:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop631
loop631:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop632
loop632:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop633
loop633:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop634
loop634:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop635
loop635:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	ushr v21.4s, v4.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop636
loop636:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	ushr v21.4s, v4.4s, #0x10
	ushr v20.4s, v1.4s, #0x10
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop637
loop637:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	ushr v21.4s, v4.4s, #0x10
	ushr v20.4s, v1.4s, #0x10
	raddhn2 v17.8h, v19.4s, v10.4s
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop638
loop638:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	ushr v21.4s, v4.4s, #0x10
	ushr v20.4s, v1.4s, #0x10
	raddhn2 v17.8h, v19.4s, v10.4s
	tbl v1.16b, { v20.16b, v21.16b, v22.16b, v23.16b }, v0.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop639
loop639:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	ushr v21.4s, v4.4s, #0x10
	ushr v20.4s, v1.4s, #0x10
	raddhn2 v17.8h, v19.4s, v10.4s
	tbl v1.16b, { v20.16b, v21.16b, v22.16b, v23.16b }, v0.16b
	uzp1 v3.16b, v3.16b, v17.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop640
loop640:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	ushr v21.4s, v4.4s, #0x10
	ushr v20.4s, v1.4s, #0x10
	raddhn2 v17.8h, v19.4s, v10.4s
	tbl v1.16b, { v20.16b, v21.16b, v22.16b, v23.16b }, v0.16b
	uzp1 v3.16b, v3.16b, v17.16b
	str q3, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop641
loop641:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	ushr v21.4s, v4.4s, #0x10
	ushr v20.4s, v1.4s, #0x10
	raddhn2 v17.8h, v19.4s, v10.4s
	tbl v1.16b, { v20.16b, v21.16b, v22.16b, v23.16b }, v0.16b
	uzp1 v3.16b, v3.16b, v17.16b
	str q3, [x1]
	str q2, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop642
loop642:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldr q0, [x1]
	ld3 { v1.16b, v2.16b, v3.16b }, [x5], #48
	ushll v4.8h, v1.8b, #0x0
	ushll2 v7.8h, v1.16b, #0x0
	ushll2 v1.8h, v3.16b, #0x0
	ushll v6.8h, v3.8b, #0x0
	umull2 v18.4s, v1.8h, v30.8h
	umull v17.4s, v1.4h, v8.4h
	umull2 v3.4s, v6.8h, v30.8h
	ushll v5.8h, v2.8b, #0x0
	ushll2 v16.8h, v2.16b, #0x0
	umull v2.4s, v6.4h, v8.4h
	umlsl2 v18.4s, v7.8h, v27.8h
	umlsl v17.4s, v7.4h, v27.4h
	umlsl2 v18.4s, v16.8h, v28.8h
	umlsl2 v3.4s, v4.8h, v27.8h
	umlsl v17.4s, v16.4h, v28.4h
	umlsl v2.4s, v4.4h, v27.4h
	umlsl2 v3.4s, v5.8h, v28.8h
	umlsl v2.4s, v5.4h, v28.4h
	add v18.4s, v18.4s, v9.4s
	add v17.4s, v17.4s, v9.4s
	add v3.4s, v3.4s, v9.4s
	ushr v21.4s, v18.4s, #0x10
	add v2.4s, v2.4s, v9.4s
	ushr v20.4s, v17.4s, #0x10
	ushr v19.4s, v3.4s, #0x10
	ushr v18.4s, v2.4s, #0x10
	umull v3.4s, v5.4h, v25.4h
	tbl v2.16b, { v18.16b, v19.16b, v20.16b, v21.16b }, v0.16b
	umull v18.4s, v16.4h, v25.4h
	umull2 v19.4s, v16.8h, v25.8h
	umull2 v17.4s, v5.8h, v25.8h
	umull v21.4s, v7.4h, v8.4h
	umlal v18.4s, v7.4h, v24.4h
	umlal2 v19.4s, v7.8h, v24.8h
	umull2 v7.4s, v7.8h, v30.8h
	umlal v3.4s, v4.4h, v24.4h
	umlal2 v17.4s, v4.8h, v24.8h
	umull v20.4s, v4.4h, v8.4h
	umull2 v4.4s, v4.8h, v30.8h
	umlal v3.4s, v6.4h, v26.4h
	umlsl2 v7.4s, v16.8h, v29.8h
	umlsl v21.4s, v16.4h, v29.4h
	umlsl2 v7.4s, v1.8h, v31.8h
	umlsl v20.4s, v5.4h, v29.4h
	umlsl2 v4.4s, v5.8h, v29.8h
	umlsl v21.4s, v1.4h, v31.4h
	umlal2 v17.4s, v6.8h, v26.8h
	umlal v18.4s, v1.4h, v26.4h
	raddhn v3.4h, v3.4s, v10.4s
	umlsl v20.4s, v6.4h, v31.4h
	umlsl2 v4.4s, v6.8h, v31.8h
	add v5.4s, v7.4s, v9.4s
	add v6.4s, v21.4s, v9.4s
	umlal2 v19.4s, v1.8h, v26.8h
	raddhn2 v3.8h, v17.4s, v10.4s
	raddhn v17.4h, v18.4s, v10.4s
	add v1.4s, v20.4s, v9.4s
	add v4.4s, v4.4s, v9.4s
	ushr v23.4s, v5.4s, #0x10
	ushr v22.4s, v6.4s, #0x10
	ushr v21.4s, v4.4s, #0x10
	ushr v20.4s, v1.4s, #0x10
	raddhn2 v17.8h, v19.4s, v10.4s
	tbl v1.16b, { v20.16b, v21.16b, v22.16b, v23.16b }, v0.16b
	uzp1 v3.16b, v3.16b, v17.16b
	str q3, [x1]
	str q2, [x1]
	str q1, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop643
loop643:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop644
loop644:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop645
loop645:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop646
loop646:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop647
loop647:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop648
loop648:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop649
loop649:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop650
loop650:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop651
loop651:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop652
loop652:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop653
loop653:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop654
loop654:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop655
loop655:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop656
loop656:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop657
loop657:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop658
loop658:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop659
loop659:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop660
loop660:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop661
loop661:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop662
loop662:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop663
loop663:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop664
loop664:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop665
loop665:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop666
loop666:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop667
loop667:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop668
loop668:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop669
loop669:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop670
loop670:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop671
loop671:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop672
loop672:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop673
loop673:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop674
loop674:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop675
loop675:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop676
loop676:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop677
loop677:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop678
loop678:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop679
loop679:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop680
loop680:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	add v17.8h, v17.8h, v3.8h
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop681
loop681:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	add v17.8h, v17.8h, v3.8h
	rshrn v7.8b, v22.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop682
loop682:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	add v17.8h, v17.8h, v3.8h
	rshrn v7.8b, v22.8h, #0x4
	shrn2 v4.16b, v17.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop683
loop683:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	add v17.8h, v17.8h, v3.8h
	rshrn v7.8b, v22.8h, #0x4
	shrn2 v4.16b, v17.8h, #0x4
	rshrn v5.8b, v21.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop684
loop684:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	add v17.8h, v17.8h, v3.8h
	rshrn v7.8b, v22.8h, #0x4
	shrn2 v4.16b, v17.8h, #0x4
	rshrn v5.8b, v21.8h, #0x4
	rshrn2 v7.16b, v16.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop685
loop685:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	add v17.8h, v17.8h, v3.8h
	rshrn v7.8b, v22.8h, #0x4
	shrn2 v4.16b, v17.8h, #0x4
	rshrn v5.8b, v21.8h, #0x4
	rshrn2 v7.16b, v16.8h, #0x4
	rshrn2 v5.16b, v23.8h, #0x4
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop686
loop686:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	add v17.8h, v17.8h, v3.8h
	rshrn v7.8b, v22.8h, #0x4
	shrn2 v4.16b, v17.8h, #0x4
	rshrn v5.8b, v21.8h, #0x4
	rshrn2 v7.16b, v16.8h, #0x4
	rshrn2 v5.16b, v23.8h, #0x4
	st2 { v6.16b, v7.16b }, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
	.balign 64
	.globl loop687
loop687:
	sub sp,sp,#64
	stp d8,d9,[sp,#0]
	stp d10,d11,[sp,#16]
	stp d12,d13,[sp,#32]
	stp d14,d15,[sp,#48]
	.balign 16
1:
	ldur q5, [x1, #1008]
	ldur q4, [x1, #1008]
	ldur q6, [x1, #1008]
	ldr q16, [x1]
	ldr q7, [x1]
	umull v17.8h, v5.8b, v2.8b
	ldr q18, [x1]
	ushll2 v19.8h, v4.16b, #0x0
	ushll2 v20.8h, v6.16b, #0x0
	umull v21.8h, v16.8b, v2.8b
	umlal2 v19.8h, v5.16b, v0.16b
	umlal2 v20.8h, v5.16b, v0.16b
	ushll2 v5.8h, v7.16b, #0x0
	uaddw v4.8h, v17.8h, v4.8b
	uaddw v6.8h, v17.8h, v6.8b
	uaddw v7.8h, v21.8h, v7.8b
	umlal2 v5.8h, v16.16b, v0.16b
	ushll2 v17.8h, v18.16b, #0x0
	mov v22.16b, v4.16b
	uaddw v18.8h, v21.8h, v18.8b
	umlal2 v17.8h, v16.16b, v0.16b
	mla v22.8h, v7.8h, v1.8h
	mla v7.8h, v4.8h, v1.8h
	mov v16.16b, v19.16b
	mov v21.16b, v6.16b
	mla v16.8h, v5.8h, v1.8h
	mla v21.8h, v18.8h, v1.8h
	mla v5.8h, v19.8h, v1.8h
	mla v18.8h, v6.8h, v1.8h
	mov v23.16b, v20.16b
	mla v23.8h, v17.8h, v1.8h
	add v4.8h, v7.8h, v3.8h
	mla v17.8h, v20.8h, v1.8h
	shrn v6.8b, v4.8h, #0x4
	add v4.8h, v5.8h, v3.8h
	add v5.8h, v18.8h, v3.8h
	shrn2 v6.16b, v4.8h, #0x4
	shrn v4.8b, v5.8h, #0x4
	add v17.8h, v17.8h, v3.8h
	rshrn v7.8b, v22.8h, #0x4
	shrn2 v4.16b, v17.8h, #0x4
	rshrn v5.8b, v21.8h, #0x4
	rshrn2 v7.16b, v16.8h, #0x4
	rshrn2 v5.16b, v23.8h, #0x4
	st2 { v6.16b, v7.16b }, [x1]
	st2 { v4.16b, v5.16b }, [x1]
	subs x0,x0,#1
	b.ne 1b
	ldp d8,d9,[sp,#0]
	ldp d10,d11,[sp,#16]
	ldp d12,d13,[sp,#32]
	ldp d14,d15,[sp,#48]
	add sp,sp,#64
	ret
