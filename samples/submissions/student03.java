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
        int sum = 0, top = Integer.MIN_VALUE, ok = 0;
        StringBuilder lines = new StringBuilder();
        int index = 0;
        while (index < marks.length) {
            int value = marks[index++];
            sum += value;
            top = Math.max(top, value);
            String letter = value >= 80 ? "A" : value >= 60 ? "B" : value >= 40 ? "C" : "F";
            ok += letter.equals("F") ? 0 : 1;
            lines.append(value).append(' ').append(letter).append('\n');
        }
        System.out.printf("Average: %.2f%n", marks.length > 0 ? 1.0 * sum / marks.length : 0.0);
        System.out.println("Highest: " + top);
        System.out.print(lines);
        System.out.println("Passed: " + ok);
    }
}
