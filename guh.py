from fractions import Fraction


out = open('output.txt')
w = open("output2.txt",'w')

total_ev = Fraction(0,1)

for line in out.readlines():
    ev, prob = line.strip().split(' ')

    ev_n, ev_d = ev.split('/')
    prob_n, prob_d = prob.split('/')

    local_ev = Fraction(int(ev_n), int(ev_d)) * Fraction(int(prob_n), int(prob_d))
    total_ev += local_ev
print(total_ev, float(total_ev))