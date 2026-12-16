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

    static int[] walk(int[] marks, int at) {
        if (at == marks.length) return new int[] {0, 0, 0};
        int[] rest = walk(marks, at + 1);
        rest[0] += marks[at];
        rest[1] = marks[at] > rest[1] ? marks[at] : rest[1];
        rest[2] += marks[at] >= 40 ? 1 : 0;
        return rest;
    }

    static String band(int m) {
        switch (m / 20) {
            case 5:
            case 4: return "A";
            case 3: return "B";
            case 2: return "C";
            default: return "F";
        }
    }

    static void report(int[] marks) {
        int[] r = walk(marks, 0);
        System.out.println("Average: " + (r[0] * 1.0 / Math.max(1, marks.length)));
        System.out.println("Highest: " + r[1]);
        for (int m : marks) System.out.println(m + " " + band(m));
        System.out.println("Passed: " + r[2]);
    }
}
