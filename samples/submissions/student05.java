import java.util.Scanner;

public class Main {
    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        int n = in.nextInt();
        int[] marks = new int[n];
        for (int i = 0; i < n; i++) {
            marks[i] = in.nextInt();
        }
        report(marks);
    }

    static final String[] NAMES = {"F", "C", "B", "A"};
    static final int[] LIMITS = {0, 40, 60, 80};

    static void report(int[] marks) {
        int[] sorted = marks.clone();
        java.util.Arrays.sort(sorted);
        long acc = 0;
        for (int m : sorted) acc += m;
        System.out.println("Average: " + (sorted.length == 0 ? 0 : acc / (double) sorted.length));
        if (sorted.length > 0) System.out.println("Highest: " + sorted[sorted.length - 1]);
        int fails = 0;
        while (fails < sorted.length && sorted[fails] < LIMITS[1]) ++fails;
        for (int m : marks) {
            int band = LIMITS.length - 1;
            while (band > 0 && m < LIMITS[band]) band--;
            System.out.println(m + " " + NAMES[band]);
        }
        System.out.println("Passed: " + (sorted.length - fails));
    }
}
