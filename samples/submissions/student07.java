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

    static char grade(int mark) {
        if (mark >= 80) {
            return 'A';
        } else if (mark >= 60) {
            return 'B';
        } else if (mark >= 40) {
            return 'C';
        }
        return 'F';
    }

    static int highest(int[] marks) {
        int best = 0;
        for (int i = 0; i < marks.length; i++) {
            if (marks[i] > best) {
                best = marks[i];
            }
        }
        return best;
    }

    static double average(int[] marks) {
        int total = 0;
        for (int i = 0; i < marks.length; i++) {
            total = total + marks[i];
        }
        if (marks.length == 0) {
            return 0;
        }
        return (double) total / marks.length;
    }

    static void report(int[] marks) {
        System.out.println("Average: " + average(marks));
        System.out.println("Highest: " + highest(marks));
        int passed = 0;
        for (int i = 0; i < marks.length; i++) {
            if (grade(marks[i]) != 'F') {
                passed++;
            }
            System.out.println(marks[i] + " " + grade(marks[i]));
        }
        System.out.println("Passed: " + passed);
    }
}
