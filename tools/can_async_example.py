import can

# 总线1
bus1 = can.interface.Bus('can0', bustype='virtual')
# 总线2
bus2 = can.interface.Bus('can0', bustype='virtual')

# 报文1
msg1 = can.Message(arbitration_id=0xabcde, data=[1,2,3])
bus1.send(msg1)
# 报文2
msg2 = bus2.recv()

print(hex(msg1.arbitration_id))
print(hex(msg2.arbitration_id))
assert msg1.arbitration_id == msg2.arbitration_id