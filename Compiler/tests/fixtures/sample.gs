# import engine
score start() {
    score high = 100;
    check (high >= 50) {
        display "Winner";
        high += 20;
        display high;
    }
    end 0;
}
