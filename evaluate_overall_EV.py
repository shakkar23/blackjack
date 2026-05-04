from fractions import Fraction


out = open('8deck.txt')
# out2 = open('1deck_evs1','w')
total_ev = Fraction(0,1)

for line in out.readlines():
    ev, prob = line.strip().split(' ')[-2:]

    ev_n, ev_d = ev.split('/')
    prob_n, prob_d = prob.split('/')

    local_ev = Fraction(int(ev_n), int(ev_d))
    local_prob = Fraction(int(prob_n), int(prob_d))
    total_ev += local_ev * local_prob
print(total_ev, float(total_ev))