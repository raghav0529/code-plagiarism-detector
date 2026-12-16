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

    static void report(int[] marks) {
        int s = 0, mx = Integer.MIN_VALUE, count = 0;
        StringBuilder out = new StringBuilder();
        int p = 0;
        while (p < marks.length) {
            int m = marks[p++];
            s += m;
            mx = Math.max(mx, m);
            String g = m >= 80 ? "A" : m >= 60 ? "B" : m >= 40 ? "C" : "F";
            count += g.equals("F") ? 0 : 1;
            out.append(m).append(' ').append(g).append('\n');
        }
        System.out.printf("Average: %.2f%n", marks.length > 0 ? 1.0 * s / marks.length : 0.0);
        System.out.println("Highest: " + mx);
        System.out.print(out);
        System.out.println("Passed: " + count);
    }
}
